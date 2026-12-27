/*
 * rexdirs.h - REXCORE: which file the LOAD_LIBRARY_SEARCH_... flags mean, on a
 *             system whose loader does not know them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Part of rexcore.c.
 *
 * Since Windows 8 (7 with KB2533623) a program can say where a DLL is to be
 * looked for: in the program's folder, in the folders it named with
 * AddDllDirectory, in the system folder, all three by default
 * (SetDefaultDllDirectories).  Nowhere else then - not in the current folder,
 * not along PATH.  Older loaders have one list and take no other, so the file
 * is found here and loaded by its path.  Measured against Wine's module test on
 * NT 3.1: "winetestdll.dll" came from the current folder whatever was asked for.
 *
 * What RetroExtender puts in the place of a DLL this system lacks counts as
 * being in the system folder.
 */
#define LLS_DIR  0x0100UL           /* the DLL's own folder: for the DLLs it imports */
#define LLS_APP  0x0200UL
#define LLS_USER 0x0400UL
#define LLS_SYS  0x0800UL
#define LLS_DEF  0x1000UL
#define LLS_ALL  0x1F00UL
typedef int (WINAPI *LLS_DIRS)(DWORD *, WCHAR *, int, int);
/* the folders the program has named, "a;b" (one: only SetDllDirectory's); how many */
static int lls_dirs(DWORD *def, WCHAR *out, int cap, int one)                          /* out NULL: only whether there are any */
{
    static LLS_DIRS f; static int asked;
    if (!asked && g_shim) { asked = 1; f = (LLS_DIRS)p_GetProcAddress(g_shim, "RexDllDirs"); }
    *def = 0; if (out) out[0] = 0;
    return f ? f(def, out, cap, one) : 0;
}
static int lls_there(const char *p)
{
    char b[MAX_PATH * 2]; DWORD a, e = GetLastError();
    a = GetFileAttributesA(lfn_a(p, b) ? b : p); SetLastError(e);
    return a != 0xFFFFFFFFUL && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
static int lls_try(const char *dir, const char *name, char *out)                       /* out: MAX_PATH */
{
    int k = lstrlenA(dir), n = lstrlenA(name), i, dot = 0;
    for (i = n; i > 0 && name[i - 1] != '\\' && name[i - 1] != '/'; i--) if (name[i - 1] == '.') dot = 1;
    if (!k || k + n + 6 >= MAX_PATH) return 0;
    lstrcpyA(out, dir); if (out[k - 1] != '\\') out[k++] = '\\';
    lstrcpyA(out + k, name);
    if (name[n - 1] == '.') out[k + n - 1] = 0; else if (!dot) lstrcatA(out, ".DLL");
    return lls_there(out);
}
/* The folders are behind PATH as well, for the DLLs a DLL imports: those the
 * system's loader looks for itself (Winamp's plug-ins import libmp4v2.dll from
 * the Shared\ it gave to SetDllDirectory; found by worker `apps`), and REXLDR,
 * which prepares them, looks there too.  By their short names on NT 3.1's FAT. */
static void lls_onpath(const WCHAR *w)
{
    const WCHAR *q; char d[MAX_PATH], s[MAX_PATH * 2]; int k;
    for (; *w; w = *q ? q + 1 : q) {
        for (q = w; *q && *q != ';'; q++) ;
        k = WideCharToMultiByte(CP_ACP, 0, w, (int)(q - w), d, MAX_PATH - 4, NULL, NULL);
        if (k <= 0) continue;
        d[k] = 0; if (lfn_a(d, s) && lstrlenA(s) < MAX_PATH - 4) { lstrcpyA(d, s); k = lstrlenA(d); }
        lstrcpyA(d + k, d[k - 1] == '\\' ? "x" : "\\x"); path_add(d);
    }
}
/* name: as asked for, *fl: the flags, on return without those of the search.
 * 0: load it as it is; 1: out is the file; 2: it is in none of the folders; 3: flags that do not go together */
static HMODULE lfn_module(const char *n);
static int lls_find(const char *name, DWORD *fl, char *out, DWORD *eff)                /* *eff: with the default ones, where the call named none */
{
    DWORD def, f = *fl; WCHAR *w, *p, *q; char d[MAX_PATH]; int r = 2, n, k, dir = has_dir_a(name), whole, own = 0, e = (int)GetLastError();
    if (ll_flags(LLS_SYS, 0) == LLS_SYS) return 0;                                    /* this loader knows them */
    if ((f & 8) && (f & LLS_ALL)) return 3;
    if (!(f & LLS_ALL) && !lls_dirs(&def, NULL, 0, 0) && !def) return 0;
    w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, 4096 * sizeof(WCHAR)); if (!w) return 0;
    n = lls_dirs(&def, w, 4096, 0);
    if (!(f & LLS_ALL) && def) f |= def | (f & 8 ? LLS_DIR : 0);
    whole = name[0] == '\\' || name[0] == '/' || (name[0] && name[1] == ':' && (name[2] == '\\' || name[2] == '/'));
    if ((f & LLS_DIR) && !whole) { HeapFree(GetProcessHeap(), 0, w); return 3; }
    *eff = f;
    *fl = (f & ~LLS_ALL) | (f & LLS_DIR ? 8 : 0);                                      /* LOAD_WITH_ALTERED_SEARCH_PATH */
    if (f & (LLS_USER | LLS_DEF)) lls_onpath(w);
    else if (!(f & LLS_ALL)) { n = lls_dirs(&def, w, 4096, 1); own = 1; if (n) lls_onpath(w); }
    if (whole || name[1] == ':' || (!dir && GetModuleHandleA(name))) { HeapFree(GetProcessHeap(), 0, w); SetLastError((DWORD)e); return 0; }      /* a path, or loaded already */
    if (!dir) {                                                                       /* loaded already, by a long name this system does not keep (.NET 4.8 loads WPF's PresentationNative_v0400.dll by its path, then asks for the name) */
        HMODULE m = lfn_module(name);
        if (m && (k = (int)GetModuleFileNameA(m, out, MAX_PATH)) > 0 && k < MAX_PATH) { HeapFree(GetProcessHeap(), 0, w); SetLastError((DWORD)e); return 1; }
    }
    if (own && !n) { HeapFree(GetProcessHeap(), 0, w); return 0; }
    if (own || (f & (LLS_APP | LLS_DEF))) {
        k = (int)GetModuleFileNameA(NULL, d, MAX_PATH);
        while (k > 0 && d[k - 1] != '\\') k--;
        d[k > 0 ? k : 0] = 0;
        if (k > 0 && lls_try(d, name, out)) r = own ? 0 : 1;
    }
    if (r == 2 && (own || (f & (LLS_USER | LLS_DEF)))) for (p = w; n && *p && r == 2; p = q) {
        for (q = p; *q && *q != ';'; q++) ;
        k = WideCharToMultiByte(CP_ACP, 0, p, (int)(q - p), d, MAX_PATH - 4, NULL, NULL);
        if (k > 0) { d[k] = 0; if (lls_try(d, name, out)) r = 1; }
        if (*q) q++;
    }
    if (r == 2 && !own && (f & (LLS_SYS | LLS_DEF))) { k = (int)GetSystemDirectoryA(d, MAX_PATH - 2); if (k > 0 && k < MAX_PATH - 2 && lls_try(d, name, out)) r = 1; }
    HeapFree(GetProcessHeap(), 0, w); SetLastError((DWORD)e);
    return r == 2 && own ? 0 : r;                                                     /* (SetDllDirectory: then where the system looks) */
}
/* somebody wants to be told of DLLs that come and go (LdrRegisterDllNotification) */
static void dlls_changed(void)
{
    static void (WINAPI *f)(void); static int asked;
    if (!asked && g_shim) { asked = 1; f = (void (WINAPI *)(void))p_GetProcAddress(g_shim, "RexDllsChanged"); }
    if (f) f();
}
