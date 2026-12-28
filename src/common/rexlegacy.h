/*
 * rexlegacy.h - helpers that keep REX's own binaries loadable on the oldest
 * targets (Windows NT 3.1 and Windows 95 RTM).
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * tools/tiercheck.py checks every REX binary against the real export tables
 * of NT 3.1 / 95 RTM / 98 FE / 2000.  A few common Win32 calls are absent on
 * the oldest of them, and a static import of any one makes the loader refuse
 * the whole image:
 *
 *   GetVersionExA, CompareStringA, DisableThreadLibraryCalls, lstrcpynA,
 *   RegisterClassExA                       - not exported by NT 3.1
 *   InterlockedCompareExchange             - not exported by NT 3.1 or 95
 *
 * These helpers resolve such calls at run time or implement them directly, so
 * REX imports nothing that the host lacks.  Header-only (all static).
 */
#ifndef REXLEGACY_H
#define REXLEGACY_H

#include <windows.h>

/* compare-and-swap without importing InterlockedCompareExchange (486+) */
#if defined(__WATCOMC__)
long rexl_cas(long volatile *p, long xchg, long cmp);
#pragma aux rexl_cas = "lock cmpxchg [ecx], edx" \
    parm [ecx] [edx] [eax] value [eax] modify exact [eax];
#else
static __inline long rexl_cas(long volatile *p, long xchg, long cmp)
{ return __sync_val_compare_and_swap(p, cmp, xchg); }
#endif

/* add to a counter and return its new value.  (InterlockedIncrement and
 * InterlockedDecrement of Windows NT 3.x and Windows 95 return only a number
 * with the sign of the new value - REX's own code never asks them for it.) */
static __inline long rexl_add(long volatile *p, long d)
{
    long o;
    do { o = *p; } while (rexl_cas(p, o + d, o) != o);
    return o + d;
}

/* pointer-sized CAS (x64 builds use the 64-bit builtin) */
#if defined(_WIN64)
static __inline void *rexl_casp(void *volatile *p, void *xchg, void *cmp)
{ return __sync_val_compare_and_swap(p, cmp, xchg); }
#else
#define rexl_casp(p, x, c) \
    ((void *)rexl_cas((long volatile *)(p), (long)(x), (long)(c)))
#endif

/* One-time initialisation of a global critical section, safe when several
 * threads arrive at once: 0 = not yet, 1 = being initialised, 2 = ready.
 * (A plain "exchange the flag, then initialise" lets a second thread enter
 * the section before the first has finished initialising it.) */
/* On Windows NT 3.1 InitializeCriticalSection waits for the process mutant,
 * the loader's lock.  A thread that starts holds it while the DLLs hear of
 * it; when one of them came here and another thread was at work below, each
 * waited for the other (Chrome 159 stood still so at its start).  There the
 * section is made on the stack first and then only moved: nobody waits for a
 * thread that may wait itself. */
static void rexl_cs_once_(long volatile *st, CRITICAL_SECTION *cs)
{
#ifndef _WIN64
    if (*st != 2) {
        DWORD ver = GetVersion();
        if (LOBYTE(LOWORD(ver)) == 3 && HIBYTE(LOWORD(ver)) < 50 && !(ver & 0x80000000UL)) {
            CRITICAL_SECTION t;
            InitializeCriticalSection(&t);
            if (rexl_cas(st, 1, 0) == 0) {
                *cs = t; if (cs->DebugInfo) ((CRITICAL_SECTION **)cs->DebugInfo)[1] = cs;      /* (RTL_CRITICAL_SECTION_DEBUG.CriticalSection) */
                rexl_cas(st, 2, 1);
            } else { DeleteCriticalSection(&t); while (*st != 2) Sleep(0); }
            return;
        }
    }
#endif
    for (;;) {
        long v;
        if (*st == 2) return;
        v = rexl_cas(st, 1, 0);
        if (v == 0) { InitializeCriticalSection(cs); rexl_cas(st, 2, 1); return; }
        if (v == 2) return;
        Sleep(0);
    }
}
#define rexl_cs_once(st, cs) rexl_cs_once_((long volatile *)(st), (cs))

/* A line at the end of a file that several processes write to (REX_TRACE).
 * "Go to the end, then write" lost lines when two did so at once: of nine
 * processes of Chrome the ends of two were missing.  Windows NT puts it at the
 * end in one step for a handle that may append and nothing else. */
static void rexl_append(const char *path, const char *line)
{
    DWORD n, nt = !(GetVersion() & 0x80000000UL); HANDLE h = INVALID_HANDLE_VALUE;
    if (nt) h = CreateFileA(path, 4 /* FILE_APPEND_DATA */ | SYNCHRONIZE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    SetFilePointer(h, 0, NULL, FILE_END);
    WriteFile(h, line, (DWORD)lstrlenA(line), &n, NULL);
    CloseHandle(h);
}

/* The name of a mark file beside path: the extension's first letter and two
 * of the tag's ("PUTTY.EXE", "NP" -> "PUTTY.ENP").  An 8.3 name stays an 8.3
 * name - NT 3.1's FAT has no long names, "PUTTY.EXE.NEW" could not be made
 * there (REXLDR fell back to a twin in _REX\). */
static void rexl_mark83(const char *path, const char *tag, char *out, int cap)
{
    int n = lstrlenA(path), dot = -1, i;
    for (i = n - 1; i >= 0 && path[i] != '\\' && path[i] != '/'; i--) if (path[i] == '.') { dot = i; break; }
    if (n + 5 >= cap) { out[0] = 0; return; }
    if (dot < 0) { lstrcpyA(out, path); lstrcatA(out, "._"); out[n + 2] = tag[0]; out[n + 3] = tag[1]; out[n + 4] = 0; return; }
    for (i = 0; i <= dot; i++) out[i] = path[i];
    out[dot + 1] = path[dot + 1] ? path[dot + 1] : '_';
    out[dot + 2] = tag[0]; out[dot + 3] = tag[1]; out[dot + 4] = 0;
}
static FARPROC rexl_proc(const char *dll, const char *fn)       /* the last error stays what it was */
{
    DWORD e = GetLastError(); HMODULE m = GetModuleHandleA(dll); FARPROC f = m ? GetProcAddress(m, fn) : NULL;
    SetLastError(e);
    return f;
}

/* GetWindowThreadProcessId for what is asked again and again.  NT 3.51 has windows whose thread it tells and whose process it cannot:
 * USER32 meets an access violation of its own, handled, that every debugger and Dr. Watson shows.  Each of them is asked once. */
static DWORD rexl_window_pid(HWND w)
{
    static HWND bad[8]; static int n; DWORD pid = 0; int i;
    for (i = 0; i < 8; i++) if (w && bad[i] == w) return 0;
    if (w) GetWindowThreadProcessId(w, &pid);
    if (w && !pid && IsWindow(w)) { bad[n & 7] = w; n++; }
    return pid;
}
static void rexl_disable_thread_calls(HINSTANCE h)
{
    typedef BOOL (WINAPI *PFN)(HMODULE);
    PFN f = (PFN)rexl_proc("KERNEL32.DLL", "DisableThreadLibraryCalls");
    if (f) f(h);
}

static BOOL rexl_get_version_ex(OSVERSIONINFOA *vi)
{
    typedef BOOL (WINAPI *PFN)(OSVERSIONINFOA *);
    PFN f = (PFN)rexl_proc("KERNEL32.DLL", "GetVersionExA");
    DWORD v;
    if (f) return f(vi);
    /* NT 3.1 has no GetVersionEx: build the answer from GetVersion */
    if (!vi || vi->dwOSVersionInfoSize < sizeof(OSVERSIONINFOA)) return FALSE;
    v = GetVersion();
    vi->dwMajorVersion = LOBYTE(LOWORD(v));
    vi->dwMinorVersion = HIBYTE(LOWORD(v));
    vi->dwPlatformId = (v & 0x80000000UL) ? 1 : 2;
    vi->dwBuildNumber = (v & 0x80000000UL) ? 0 : (HIWORD(v) & 0x7FFF);
    if (vi->dwMajorVersion == 3 && vi->dwMinorVersion == 10 && !vi->dwBuildNumber) vi->dwBuildNumber = 528;
    vi->szCSDVersion[0] = 0;
    return TRUE;
}

/* ASCII case-insensitive compare of the first n chars; 0 when equal */
static int rexl_strnicmp(const char *a, const char *b, int n)
{
    while (n-- > 0) {
        int x = (unsigned char)*a++, y = (unsigned char)*b++;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return x - y;
        if (!x) break;
    }
    return 0;
}

/* lstrcpynA semantics: copy at most n-1 chars and always terminate */
static char *rexl_strcpyn(char *d, const char *s, int n)
{
    char *r = d;
    if (n <= 0) return d;
    while (--n > 0 && *s) *d++ = *s++;
    *d = '\0';
    return r;
}

/* RetroExtender's own programs: never prepared, and none of them gets the
 * program-side hooks.  REXLDR.COM was missing in REXCORE's and REXLDR's lists:
 * a prepared program that started it (measured on NT 3.51, probe PROFRACE) got
 * it prepared, its GetProcAddress was REXCORE's from then on and found every
 * function of REXSHIM in the system's DLLs - the runtime DLLs of the next
 * programs went to ROSRT\_C with imports the system does not have ("The
 * procedure entry point vDbgPrintExWithPrefix could not be located in
 * ntdll.dll", Chrome's set-up). */
static int rexl_own_exe(const char *path)
{
    static const char *own[] = { "REXLDR.EXE", "REXLDR.COM", "REXSETUP.EXE", "REXUNINS.EXE", "REXCFG.EXE", "REXPATCH.EXE" }; const char *b = path; int i;
    for (; *path; path++) if (*path == '\\' || *path == '/' || *path == ':') b = path + 1;
    for (i = 0; i < (int)(sizeof own / sizeof own[0]); i++) if (!rexl_strnicmp(b, own[i], 260)) return 1;
    return 0;
}

/* A library of the system for RetroExtender's own programs.  They stand in the
 * folder that holds the runtime for other programs (COMCTL32.DLL, SHLWAPI.DLL,
 * MSVCRT.DLL: made for later systems, prepared only when REXLDR puts them
 * beside a program), and Windows looks for the imports of its own libraries
 * there first.  Seen on NT 3.51: REXCFG, COMDLG32 -> that COMCTL32 ->
 * "vDbgPrintExWithPrefix could not be located in ntdll.dll".  The system's own
 * are loaded first, by their full names. */
static HMODULE rexl_syslib(const char *name)
{
    static const char *first[] = { "\\MSVCRT.DLL", "\\SHLWAPI.DLL", "\\COMCTL32.DLL" }; char b[MAX_PATH + 16]; int i; UINT n;
    for (i = 0; i < 3; i++) {
        n = GetSystemDirectoryA(b, MAX_PATH);
        if (!n || n >= MAX_PATH) break;
        lstrcpyA(b + n, first[i]);
        if (GetFileAttributesA(b) != 0xFFFFFFFFUL) LoadLibraryA(b);
    }
    return LoadLibraryA(name);
}

/* An export of Windows 95 / 98 / ME that only says "not implemented".  KERNEL32, USER32, GDI32 and ADVAPI32: xor eax,eax / mov cl,n /
 * jmp to a common end.  SHELL32, WINMM and the CryptoAPI: push 120 / call [SetLastError] / 0 or an error number / ret. */
static int rexl_say120(const void *p)
{
    const unsigned char *c = (const unsigned char *)p;
    return p && c[0] == 0x6A && c[1] == 0x78 && c[2] == 0xFF && c[3] == 0x15 && ((c[8] == 0x33 && c[9] == 0xC0 && c[10] == 0xC2) || (c[8] == 0xB8 && c[13] == 0xC2));
}
static int rexl_stub9x(const void *p)
{
    const unsigned char *c = (const unsigned char *)p;
    if (!p || !(GetVersion() & 0x80000000UL)) return 0;
    return (c[0] == 0x33 && c[1] == 0xC0 && c[2] == 0xB1 && c[4] == 0xE9) || rexl_say120(p);
}

/* The same question with the name.  SHELL32 of Windows 98 has a third form for Unicode functions, "xor eax,eax / ret n"
 * (SHGetFileInfoW, ShellExecuteExW, SHFileOperationW, SHBrowseForFolderW, FindExecutableW ...: 7-Zip's list had no icons).
 * A function that ends in W and does only that is none; another one may well have nothing to do but return 0. */
static int rexl_stub9xn(const char *fn, const void *p)
{
    const unsigned char *c = (const unsigned char *)p; int n;
    if (!p || !(GetVersion() & 0x80000000UL)) return 0;
    if (rexl_stub9x(p)) return 1;
    for (n = 0; fn[n]; n++) ;
    return n > 1 && fn[n - 1] == 'W' && c[0] == 0x33 && c[1] == 0xC0 && (c[2] == 0xC2 || c[2] == 0xC3);
}

/* an export of Windows 9x's NTDLL that is nothing but a "ret" (RtlAllocateHeap ...; shimapi248.c): not the function */
static int rexl_empty9x(const char *fn, const void *p)
{
    const unsigned char *c = (const unsigned char *)p;
    if (!p || !(GetVersion() & 0x80000000UL) || (c[0] != 0xC2 && c[0] != 0xC3)) return 0;
    return (fn[0] == 'R' && fn[1] == 't' && fn[2] == 'l') || (fn[0] == 'N' && fn[1] == 't') || (fn[0] == 'Z' && fn[1] == 'w') || (fn[0] == 'D' && fn[1] == 'b' && fn[2] == 'g');
}

/* An export of Windows NT 3.5 / 3.51 that is there in name only: the functions Windows 95 brought were put into the export
 * tables before they were written.  "push 120 / call [SetLastError] / a failure value / ret" in GDI32 (EnumFontFamiliesEx:
 * programs found no font at all), USER32 (FindWindowEx, DrawTextEx, DrawState, TrackPopupMenuEx, ShowWindowAsync ...), KERNEL32,
 * IMM32 and SETUPAPI, with a "push 3" before it in SHELL32 (SHFileOperation, ShellExecuteEx, SHGetFileInfo ...);
 * "mov eax,120 / ret" in ADVAPI32; "mov eax,5 or 8 / ret" for WINMM's MIDI streams.  All of NT 3.51's DLLs were read for it:
 * tools' stubs35.py found 80 such functions that REXSHIM has. */
static int rexl_stub35(const char *fn, const void *p)
{
    const unsigned char *c = (const unsigned char *)p; DWORD v = GetVersion();
    if (!p || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    if (c[0] == 0xB8 && !c[2] && !c[3] && !c[4] && c[5] == 0xC2)
        return c[1] == 120 || (fn && fn[0] == 'm' && fn[1] == 'i' && fn[2] == 'd' && fn[3] == 'i' && fn[4] == 'S' && (c[1] == 5 || c[1] == 8));
    if (c[0] == 0x6A && c[1] == 3) c += 2;
    if (c[0] != 0x6A || c[1] != 0x78) return 0;
    if (c[2] == 0xFF && c[3] == 0x15) c += 8; else if (c[2] == 0xE8) c += 7; else return 0;
    if (c[0] == 0x33 && c[1] == 0xC0) return c[2] == 0xC2 || c[2] == 0xC3;
    if (c[0] == 0xB8) return c[5] == 0xC2 || c[5] == 0xC3;
    return c[0] == 0x8B && c[1] == 0x44 && c[2] == 0x24 && c[4] == 0xC2;                    /* (SetMessageExtraInfo: gives back what it got) */
}

/* SHELL32's number 680 is IsUserAnAdmin since version 5.0 (Windows 2000, ME).
 * Version 4.72 (Windows 98, Internet Explorer 4's desktop on 95 and NT 4.0) has
 * another function there, which takes an argument: CrystalDiskInfo got its 0
 * for "no administrator" and started itself again without end.  1: such a one */
static int rexl_shell680(HMODULE m)
{
    typedef HRESULT (WINAPI *V)(DWORD *); static int old = -1; DWORD d[5]; V v;
    if (old < 0) { d[0] = sizeof d; d[1] = 0; v = m ? (V)GetProcAddress(m, "DllGetVersion") : NULL; old = !v || FAILED(v(d)) || d[1] < 5; }
    return old;
}

/* COMCTL32's 410 - 413 (SetWindowSubclass, Get..., Remove..., DefSubclassProc) before Windows XP: all four are REXSHIM's, or
 * none.  Its chain (shimapi19.c) and the system's do not know each other, so a program with one of them from here and one from
 * there loses the subclassing (Java 8's frames on NT 3.51 with COMCTL32 5.81: created, and never shown). */
static int rexl_own_subclass(const char *dll, unsigned long o)
{
    DWORD v = GetVersion();
    if (o < 410 || o > 413 || (lstrcmpiA(dll, "COMCTL32.DLL") && lstrcmpiA(dll, "COMCTL32"))) return 0;
    return (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5 || (LOBYTE(LOWORD(v)) == 5 && !HIBYTE(LOWORD(v)));
}

/* Numbers of SHELL32 and SHLWAPI are not the same function in every version.
 * Windows 98's SHELL32 has InternalExtractIconListW at 245, where Windows 2000
 * and later have SHTestTokenMembership: three arguments taken off the stack
 * instead of two (Task Manager of Windows XP fell).  1: number `o` of this DLL
 * is not `want`: the DLL itself gives it another name, or it does nothing but
 * return 0, or it is the ANSI function under the number of the Unicode one
 * (Windows 95 / 98 / ME).  Asked on systems before Windows 2000 only. */
/* `dll` (with or without ".DLL") is this one of the two whose numbers changed? */
static int rexl_ord_dll(const char *dll, const char *is)
{
    char a[16]; int i;
    if (lstrlenA(dll) > 11) return 0;
    for (i = 0; dll[i] && dll[i] != '.'; i++) a[i] = dll[i];
    lstrcpyA(a + i, ".dll");
    return !lstrcmpiA(a, is) && (!lstrcmpiA(a, "shell32.dll") || !lstrcmpiA(a, "shlwapi.dll"));
}
static int rexl_ord_other(HMODULE m, unsigned o, const char *want)
{
    const unsigned char *b = (const unsigned char *)m, *c; const IMAGE_NT_HEADERS *nt; const IMAGE_EXPORT_DIRECTORY *x;
    const DWORD *fn, *na; const WORD *no; DWORD v = GetVersion(), i, k; const char *q; int n9 = (v & 0x80000000UL) != 0;
    if (!m || !want || (!n9 && LOBYTE(LOWORD(v)) >= 5)) return 0;
    nt = (const IMAGE_NT_HEADERS *)(b + ((const IMAGE_DOS_HEADER *)b)->e_lfanew);
    if (!nt->OptionalHeader.DataDirectory[0].VirtualAddress) return 0;
    x = (const IMAGE_EXPORT_DIRECTORY *)(b + nt->OptionalHeader.DataDirectory[0].VirtualAddress);
    if (o < x->Base || (k = o - x->Base) >= x->NumberOfFunctions) return 0;
    fn = (const DWORD *)(b + (DWORD)(ULONG_PTR)x->AddressOfFunctions); na = (const DWORD *)(b + (DWORD)(ULONG_PTR)x->AddressOfNames);
    no = (const WORD *)(b + (DWORD)(ULONG_PTR)x->AddressOfNameOrdinals);
    if (!fn[k]) return 0;
    for (i = 0; i < x->NumberOfNames; i++) if (no[i] == k) return lstrcmpA((const char *)(b + na[i]), want) != 0;
    c = b + fn[k];
    if (c[0] == 0x33 && c[1] == 0xC0 && (c[2] == 0xC3 || c[2] == 0xC2)) return 1;
    for (q = want; *q; q++) ;
    if (n9 && q > want && q[-1] == 'W') for (i = 0; i < x->NumberOfFunctions; i++) if (i != k && fn[i] == fn[k]) return 1;
    return 0;
}

/* Has the display driver an OpenGL of its own?  Asked the way Windows' OPENGL32.DLL asks it (OPENGL_GETINFO: a whole one, an ICD;
 * MCDFUNCS: the smaller kind of NT 4.0), without loading either. */
static int rexl_hard_gl(void)
{
    static int hard = -1; HDC dc; int esc;
    if (hard >= 0) return hard;
    hard = 0;
    if ((dc = GetDC(NULL)) != NULL) {
        esc = 4353 /* OPENGL_GETINFO */; if (ExtEscape(dc, 8 /* QUERYESCSUPPORT */, sizeof esc, (LPCSTR)&esc, 0, NULL) > 0) hard = 1;
        esc = 3089 /* MCDFUNCS */;       if (ExtEscape(dc, 8, sizeof esc, (LPCSTR)&esc, 0, NULL) > 0) hard = 1;
        ReleaseDC(NULL, dc);
    }
    return hard;
}
static int rexl_nt31_gl(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) < 50; }
/* OPENGL32.DLL of a system whose display driver has no OpenGL: drawn by the processor in any case, and Windows' own is version 1.0
 * or 1.1 (NT 3.1 and 95 have none; the display driver WINVBE 1.3 brings NT 3.1 a 2.1).  RetroExtender's goes on to 4.5, which
 * programs ask for, so it is used there; REX_SYSTEM_GL=1 keeps the system's. */
static int rexl_soft_gl(const char *dll)
{
    char e[4]; int i; static const char n[] = "OPENGL32.DLL";
    for (i = 0; n[i]; i++) if ((dll[i] >= 'a' && dll[i] <= 'z' ? dll[i] - 32 : dll[i]) != n[i]) return 0;
    if (dll[i] || LOBYTE(LOWORD(GetVersion())) >= 6 || GetEnvironmentVariableA("REX_SYSTEM_GL", e, sizeof e)) return 0;
    return rexl_nt31_gl() || !rexl_hard_gl();
}
/* Was this image made for something newer than the Windows it runs on?  The linkers write the wanted version twice, as that of
 * the operating system too, and REXLDR lowers only the subsystem's; or it was linked with Visual C++ 2015 or later (LLVM's
 * linker says the same), or in 2016 or later. */
static int rexl_young_image(const IMAGE_NT_HEADERS *n)
{
    DWORD v = GetVersion(), host = (DWORD)LOBYTE(LOWORD(v)) << 16 | HIBYTE(LOWORD(v)), t = n->FileHeader.TimeDateStamp;
    DWORD os = (DWORD)n->OptionalHeader.MajorOperatingSystemVersion << 16 | n->OptionalHeader.MinorOperatingSystemVersion, sub = (DWORD)n->OptionalHeader.MajorSubsystemVersion << 16 | n->OptionalHeader.MinorSubsystemVersion;
    if (os > host && os < 0x00100000UL) return 1;
    if (sub > host && sub < 0x00100000UL) return 1;
    if (n->OptionalHeader.MajorLinkerVersion >= 14 && n->OptionalHeader.MajorLinkerVersion < 48) return 1;
    return t >= 0x5685C180UL /* 1 January 2016 */ && t < 0x80000000UL;
}
#endif /* REXLEGACY_H */
