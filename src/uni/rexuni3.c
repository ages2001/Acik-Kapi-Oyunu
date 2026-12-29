/*
 * rexuni3.c - REXUNI.DLL batch 3: the rest of the Unicode surface that
 *             Unicode-only applications (7-Zip 24, Python 3, ...) use on 9x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Same approach as rexuni.c / rexuni2.c: convert to the ANSI form and call
 * it.  Where Windows 9x has no ANSI equivalent at all (security descriptors,
 * LSA accounts, hard links) the call fails with the error the 9x stub would
 * have returned, so callers take their existing "not supported" path - but
 * now on purpose rather than through a stub that also breaks the common
 * cases.
 *
 * kernel32  CompareStringW CopyFileExW CreateEventW CreateMutexW
 *           CreateSemaphoreW CreateFileMappingW CreateHardLinkW CreateProcessW
 *           FindFirstChangeNotificationW FormatMessageW GetCommandLineW
 *           GetEnvironmentStringsW FreeEnvironmentStringsW
 *           GetCompressedFileSizeW GetDiskFreeSpaceExW GetDiskFreeSpaceW
 *           MoveFileWithProgressW MoveFileExW Process32FirstW Process32NextW
 *           GetShortPathNameW GetLongPathNameW GetSystemDirectoryW
 *           GetWindowsDirectoryW GetTempFileNameW GetDriveTypeW
 *           GetVolumeInformationW
 * advapi32  GetUserNameW RegDeleteKeyW RegDeleteValueW RegEnumKeyExW
 *           RegEnumValueW RegQueryInfoKeyW GetFileSecurityW SetFileSecurityW
 *           LookupAccountNameW LookupPrivilegeValueW
 * gdi32     CreateFontIndirectW GetTextExtentPoint32W ExtTextOutW
 * shell32   SHGetPathFromIDListW SHGetSpecialFolderPathW SHGetFileInfoW
 *           SHFileOperationW SHBrowseForFolderW ShellExecuteExW ExtractIconExW
 */
#include <windows.h>
#include <string.h>
#include <stddef.h>
#include "rex.h"
#include "uniface.h"

#include "rexuser.h"
#define U

static FARPROC up(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}

/* wide -> ANSI into buf, NULL stays NULL */
#include "unidev.h"
#include "../common/rexboot9.h"
int rexu_osfile(int op, const char *s, const char *d, DWORD fl); int rexu_osgone(const char *y);        /* rexuni.c */
static char *wa(LPCWSTR w, char *buf, int cb)
{
    if (!w) return NULL;
    if (!WideCharToMultiByte(CP_ACP, 0, w, -1, buf, cb, NULL, NULL)) buf[0] = 0;
    undev(buf);
    return buf;
}
static char *pa(LPCWSTR w, char *buf, int cb) { return rexsep_one(wa(w, buf, cb)); }        /* the name of a file */
static void aw(const char *a, LPWSTR w, int cch)
{
    if (!w || cch <= 0) return;
    if (!MultiByteToWideChar(CP_ACP, 0, a ? a : "", -1, w, cch)) w[0] = 0;
}
static int wlen(LPCWSTR w) { int n = 0; if (w) while (w[n]) n++; return n; }

/* double-NUL-terminated wide list -> ANSI (SHFileOperation pFrom/pTo) */
static char *walist(LPCWSTR w, char *buf, int cb)
{
    int o = 0;
    if (!w) return NULL;
    while (*w && o < cb - 2) {
        int n = WideCharToMultiByte(CP_ACP, 0, w, -1, buf + o, cb - o - 1, NULL, NULL);
        if (n <= 0) break;
        rexsep_one(buf + o); n = lstrlenA(buf + o) + 1;
        o += n;
        w += wlen(w) + 1;
    }
    buf[o] = 0; buf[o + 1] = 0;
    return buf;
}

/* ======================================================================== */
/*  kernel32                                                                */
/* ======================================================================== */

U BOOL WINAPI rexu_CopyFileExW(LPCWSTR s, LPCWSTR d, void *prog, LPVOID data, LPBOOL cancel, DWORD f)
{
    char x[MAX_PATH * 2], y[MAX_PATH * 2];
    (void)prog; (void)data; (void)cancel;          /* 9x: no progress routine */
    pa(s, x, sizeof x); pa(d, y, sizeof y);
    if (s && d && (!(f & 1) || rexu_osgone(y))) { int o = rexu_osfile(1, x, y, 0); if (o) return o > 0; }
    return CopyFileA(s ? x : NULL, d ? y : NULL, (f & 1) != 0);
}

/* an object's name: in a private namespace REXSHIM knows the real one (shimapi344.c) */
static char *oname(LPCWSTR n, char *a, int cb)
{
    typedef LPCWSTR (WINAPI *P)(LPCWSTR); static P f; HMODULE m;
    if (n && !f && (m = GetModuleHandleA("REXSHIM.DLL")) != NULL) f = (P)GetProcAddress(m, "RexObjName");
    return wa(n && f ? f(n) : n, a, cb);
}
U HANDLE WINAPI rexu_CreateEventW(LPSECURITY_ATTRIBUTES sa, BOOL man, BOOL init, LPCWSTR n)
{ char a[MAX_PATH]; return CreateEventA(sa, man, init, oname(n, a, sizeof a)); }
U HANDLE WINAPI rexu_CreateMutexW(LPSECURITY_ATTRIBUTES sa, BOOL own, LPCWSTR n)
{ char a[MAX_PATH]; return CreateMutexA(sa, own, oname(n, a, sizeof a)); }
U HANDLE WINAPI rexu_CreateSemaphoreW(LPSECURITY_ATTRIBUTES sa, LONG i, LONG m, LPCWSTR n)
{ char a[MAX_PATH]; return CreateSemaphoreA(sa, i, m, oname(n, a, sizeof a)); }
U HANDLE WINAPI rexu_OpenEventW(DWORD acc, BOOL inh, LPCWSTR n)
{ char a[MAX_PATH]; return OpenEventA(acc, inh, oname(n, a, sizeof a)); }
U HANDLE WINAPI rexu_OpenMutexW(DWORD acc, BOOL inh, LPCWSTR n)
{ char a[MAX_PATH]; return OpenMutexA(acc, inh, oname(n, a, sizeof a)); }
U HANDLE WINAPI rexu_CreateFileMappingW(HANDLE h, LPSECURITY_ATTRIBUTES sa, DWORD p, DWORD hi, DWORD lo, LPCWSTR n)
{ char a[MAX_PATH]; return CreateFileMappingA(h, sa, p, hi, lo, oname(n, a, sizeof a)); }
U HANDLE WINAPI rexu_OpenFileMappingW(DWORD acc, BOOL inh, LPCWSTR n)
{ char a[MAX_PATH]; return OpenFileMappingA(acc, inh, oname(n, a, sizeof a)); }

U BOOL WINAPI rexu_CreateHardLinkW(LPCWSTR l, LPCWSTR t, LPSECURITY_ATTRIBUTES sa)
{ (void)l; (void)t; (void)sa; SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }   /* FAT */

U BOOL WINAPI rexu_CreateProcessW(LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES psa,
                                  LPSECURITY_ATTRIBUTES tsa, BOOL inh, DWORD flags, LPVOID env,
                                  LPCWSTR dir, LPSTARTUPINFOW siw, LPPROCESS_INFORMATION pi)
{
    char a[MAX_PATH * 2], c[2048], d[MAX_PATH * 2], desk[MAX_PATH], title[MAX_PATH];
    STARTUPINFOA si;
    char *envA = NULL; BOOL r;
    memset(&si, 0, sizeof si);
    if (siw) {
        memcpy(&si, siw, sizeof si);          /* same layout, string fields differ */
        si.cb = sizeof si;
        si.lpReserved = NULL;
        si.lpDesktop = wa(siw->lpDesktop, desk, sizeof desk);
        si.lpTitle = wa(siw->lpTitle, title, sizeof title);
    } else si.cb = sizeof si;
    if (env && (flags & 0x400 /* CREATE_UNICODE_ENVIRONMENT */)) {
        LPCWSTR w = (LPCWSTR)env; int n = 0, o = 0;
        while (w[n] || w[n + 1]) n++;
        envA = (char *)LocalAlloc(LPTR, (n + 2) * 2);
        if (envA) o = WideCharToMultiByte(CP_ACP, 0, w, n + 2, envA, (n + 2) * 2, NULL, NULL);
        (void)o;
        env = envA;
        flags &= ~0x400UL;
    }
    r = CreateProcessA(pa(app, a, sizeof a), wa(cmd, c, sizeof c), psa, tsa, inh, flags, env,
                       pa(dir, d, sizeof d), &si, pi);
    if (envA) LocalFree(envA);
    return r;
}

U HANDLE WINAPI rexu_FindFirstChangeNotificationW(LPCWSTR p, BOOL sub, DWORD f)
{ char a[MAX_PATH * 2]; return FindFirstChangeNotificationA(pa(p, a, sizeof a), sub, f); }

/* The inserts of a wide message are wide: "%1" and "%1!s!" are LPWSTR.  KERNEL32's ANSI function would take them
 * for ANSI text and show the first letter.  So it only finds the text; the inserts are put in here:
 * %1 ... %99 with an optional !format! of wsprintf (with * for one or two numbers before it), %n, %r, %t, %b (a
 * blank), %0 (the end), %%, %space, %. and %!; without FORMAT_MESSAGE_ARGUMENT_ARRAY the arguments are a va_list. */
typedef struct { WCHAR *b; DWORD n, cap; int bad; } FMB;
static void fmmore(DWORD_PTR *av, int *have, int i, va_list *args) { while (*have <= i && *have < 104) av[(*have)++] = va_arg(*args, DWORD_PTR); }
static void fmput(FMB *o, const WCHAR *t, DWORD n)
{
    if (o->n + n + 1 > o->cap) { DWORD c = (o->n + n + 1) * 2 + 256; WCHAR *q = (WCHAR *)(o->b ? HeapReAlloc(GetProcessHeap(), 0, o->b, c * sizeof(WCHAR)) : HeapAlloc(GetProcessHeap(), 0, c * sizeof(WCHAR))); if (!q) { o->bad = 1; return; } o->b = q; o->cap = c; }
    CopyMemory(o->b + o->n, t, n * sizeof(WCHAR)); o->n += n; o->b[o->n] = 0;
}
static int fminserts(FMB *o, const WCHAR *t, DWORD fl, va_list *args)
{
    DWORD_PTR av[104]; int have = 0; DWORD_PTR *arr = (fl & 0x2000 /* ARGUMENT_ARRAY */) ? (DWORD_PTR *)args : NULL; const WCHAR *p;
#define FMARG(i) (arr ? arr[i] : ((have <= (i) ? (void)fmmore(av, &have, (i), args) : (void)0), av[i]))
    for (p = t; *p && !o->bad; p++) {
        int k, w, i, stars; WCHAR f[40], out[1100]; WCHAR c;
        if (*p != '%') { if (*p == 10 && (p == t || p[-1] != 13)) { static const WCHAR nl[] = { 13, 10 }; fmput(o, nl, 2); } else fmput(o, p, 1); continue; }
        c = *++p; if (!c) break;
        if (c == '0') break;
        if (c == 'n') { static const WCHAR nl[] = { 13, 10 }; fmput(o, nl, 2); continue; }
        if (c == 'r') { c = 13; fmput(o, &c, 1); continue; }
        if (c == 't') { c = 9; fmput(o, &c, 1); continue; }
        if (c == 'b') { c = ' '; fmput(o, &c, 1); continue; }
        if (c < '1' || c > '9') { fmput(o, p, 1); continue; }
        k = c - '0'; if (p[1] >= '0' && p[1] <= '9') k = k * 10 + *++p - '0';
        k--; w = stars = 0; f[w++] = '%';
        if (p[1] == '!') { for (p += 2; *p && *p != '!' && w < 30; p++) { if (*p == '*') stars++; f[w++] = *p; } if (*p != '!') return 0; }
        else f[w++] = 's';
        f[w] = 0; if (!args) return 0;
        for (i = 0; i < stars; i++) (void)FMARG(k + i);
        c = f[w - 1]; if (w >= 3 && f[w - 2] == 'h' && c == 'S') { f[w - 2] = 'S'; f[--w] = 0; } if (c == 'S') f[w - 1] = 'S';
        if (c == 's' || c == 'S') {                                          /* any length: wsprintf stops at 1024 */
            int width = 0, prec = -1, left = 0, L, z = 1, st = 0; const WCHAR *q; WCHAR *tmp = NULL; DWORD_PTR v; int ansi = c == 'S' || (w >= 3 && f[w - 2] == 'h');
            if (f[z] == '-') { left = 1; z++; } if (f[z] == '*') { width = (int)FMARG(k + st); st++; z++; } else while (f[z] >= '0' && f[z] <= '9') width = width * 10 + f[z++] - '0';
            if (f[z] == '.') { z++; prec = 0; if (f[z] == '*') { prec = (int)FMARG(k + st); st++; z++; } else while (f[z] >= '0' && f[z] <= '9') prec = prec * 10 + f[z++] - '0'; }
            if (width < 0) { left = 1; width = -width; }
            v = FMARG(k + st); if (!v) return 0;
            if (ansi) { int m = MultiByteToWideChar(CP_ACP, 0, (LPCSTR)v, -1, NULL, 0); tmp = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (m + 1) * sizeof(WCHAR)); if (!tmp) return 0; MultiByteToWideChar(CP_ACP, 0, (LPCSTR)v, -1, tmp, m); q = tmp; } else q = (const WCHAR *)v;
            for (L = 0; q[L] && (prec < 0 || L < prec); L++) ;
            c = ' '; if (!left) for (i = L; i < width; i++) fmput(o, &c, 1);
            fmput(o, q, (DWORD)L); if (left) for (i = L; i < width; i++) fmput(o, &c, 1);
            if (tmp) HeapFree(GetProcessHeap(), 0, tmp);
        } else {                                                             /* a number or a character */
            char fa[40], oa[1100]; for (i = 0; i <= w; i++) fa[i] = (char)f[i];
            if (w >= 5 && fa[w - 4] == 'I' && fa[w - 3] == '6' && fa[w - 2] == '4') return 0;       /* (wsprintf of these systems has no 64-bit numbers) */
            if (stars == 0) wsprintfA(oa, fa, FMARG(k)); else if (stars == 1) wsprintfA(oa, fa, (int)FMARG(k), FMARG(k + 1)); else wsprintfA(oa, fa, (int)FMARG(k), (int)FMARG(k + 1), FMARG(k + 2));
            i = MultiByteToWideChar(CP_ACP, 0, oa, -1, out, 1100); if (i > 1) fmput(o, out, (DWORD)i - 1);
        }
    }
#undef FMARG
    return !o->bad;
}
U DWORD WINAPI rexu_FormatMessageW(DWORD fl, LPCVOID src, DWORD id, DWORD lang,
                                   LPWSTR buf, DWORD n, va_list *args)
{
    typedef DWORD (WINAPI *P)(DWORD, LPCVOID, DWORD, DWORD, LPSTR, DWORD, va_list *);        /* REXSHIM's has the texts the system lacks (shimapi103.c) */
    HMODULE m = GetModuleHandleA("REXSHIM.DLL"); P fm = m ? (P)GetProcAddress(m, "FormatMessageA") : NULL;
    FMB o; WCHAR *t = NULL; DWORD r = 0, e = 0; int wc;
    if (!fm) fm = (P)FormatMessageA;
    if (!buf) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    if (fl & 0x100 /* ALLOCATE_BUFFER */) *(LPWSTR *)buf = NULL;
    o.b = NULL; o.n = o.cap = 0; o.bad = 0;
    if (fl & 0x400 /* FROM_STRING */) {                                      /* the text is here: nothing to ask */
        if (!src) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
        t = (WCHAR *)src;
    } else {
        char *out = NULL;
        if (!fm((fl & 0x3A00) | 0x100 | 0x200 /* IGNORE_INSERTS */, src, id, lang, (LPSTR)&out, 0, NULL) || !out) return 0;
        wc = MultiByteToWideChar(CP_ACP, 0, out, -1, NULL, 0); t = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (wc + 1) * sizeof(WCHAR)); if (t) MultiByteToWideChar(CP_ACP, 0, out, -1, t, wc);
        LocalFree(out); if (!t) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    }
    if (fl & 0x200) fmput(&o, t, (DWORD)wlen(t));
    else if (!fminserts(&o, t, fl, args)) e = o.bad ? ERROR_NOT_ENOUGH_MEMORY : ERROR_INVALID_PARAMETER;
    if (!(fl & 0x400)) HeapFree(GetProcessHeap(), 0, t);
    if (!e && !o.b) { WCHAR z = 0; fmput(&o, &z, 0); }
    if (!e && o.b) {
        if (fl & 0x100) { DWORD cap = o.n + 1 > n ? o.n + 1 : n; LPWSTR w = (LPWSTR)LocalAlloc(LMEM_FIXED, cap * sizeof(WCHAR)); if (w) { CopyMemory(w, o.b, (o.n + 1) * sizeof(WCHAR)); *(LPWSTR *)buf = w; r = o.n; } else e = ERROR_NOT_ENOUGH_MEMORY; }
        else if (o.n + 1 > n) { if (n) buf[0] = 0; e = ERROR_INSUFFICIENT_BUFFER; }
        else { CopyMemory(buf, o.b, (o.n + 1) * sizeof(WCHAR)); r = o.n; }
    }
    if (o.b) HeapFree(GetProcessHeap(), 0, o.b);
    if (e) SetLastError(e);
    return r;
}

U LPWSTR WINAPI rexu_GetCommandLineW(void)
{
    static LPWSTR cmd;
    if (!cmd) {
        LPCSTR a = GetCommandLineA();
        int n = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0);
        LPWSTR w = (LPWSTR)LocalAlloc(LPTR, (n + 1) * sizeof(WCHAR));
        if (w) { MultiByteToWideChar(CP_ACP, 0, a, -1, w, n); cmd = w; }
    }
    return cmd;
}

U LPWSTR WINAPI rexu_GetEnvironmentStringsW(void)
{
    char *a = GetEnvironmentStrings();
    int n = 0, wc;
    LPWSTR w;
    if (!a) return NULL;
    while (a[n] || a[n + 1]) n++;
    wc = MultiByteToWideChar(CP_ACP, 0, a, n + 2, NULL, 0);
    w = (LPWSTR)LocalAlloc(LPTR, (wc + 2) * sizeof(WCHAR));
    if (w) MultiByteToWideChar(CP_ACP, 0, a, n + 2, w, wc);
    FreeEnvironmentStringsA(a);
    return w;
}

U BOOL WINAPI rexu_FreeEnvironmentStringsW(LPWSTR w) { if (w) LocalFree(w); return TRUE; }

U DWORD WINAPI rexu_GetCompressedFileSizeW(LPCWSTR p, LPDWORD hi)
{
    char a[MAX_PATH * 2]; HANDLE h; DWORD lo;
    h = CreateFileA(pa(p, a, sizeof a), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                    OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0xFFFFFFFFUL;
    lo = GetFileSize(h, hi);                       /* FAT: no compression */
    CloseHandle(h);
    return lo;
}

U BOOL WINAPI rexu_GetDiskFreeSpaceW(LPCWSTR r, LPDWORD spc, LPDWORD bps, LPDWORD fc, LPDWORD tc)
{ char a[MAX_PATH]; return GetDiskFreeSpaceA(pa(r, a, sizeof a), spc, bps, fc, tc); }

U BOOL WINAPI rexu_GetDiskFreeSpaceExW(LPCWSTR r, PULARGE_INTEGER avail, PULARGE_INTEGER total,
                                       PULARGE_INTEGER freeb)
{
    typedef BOOL (WINAPI *P)(LPCSTR, PULARGE_INTEGER, PULARGE_INTEGER, PULARGE_INTEGER);
    P ex = (P)up("KERNEL32.DLL", "GetDiskFreeSpaceExA");     /* 95 OSR2+ */
    char a[MAX_PATH], root[4];
    DWORD spc, bps, fc, tc;
    char *ar = pa(r, a, sizeof a);
    if (ex) return ex(ar, avail, total, freeb);
    if (ar && ar[0] && ar[1] == ':') { root[0] = ar[0]; root[1] = ':'; root[2] = '\\'; root[3] = 0; ar = root; }
    if (!GetDiskFreeSpaceA(ar, &spc, &bps, &fc, &tc)) return FALSE;
    if (avail) avail->QuadPart = (ULONGLONG)spc * bps * fc;
    if (total) total->QuadPart = (ULONGLONG)spc * bps * tc;
    if (freeb) freeb->QuadPart = (ULONGLONG)spc * bps * fc;
    return TRUE;
}

/* MoveFileEx semantics on 9x: replace, cross-volume copy, and the
 * "at the next restart" case through WININIT.INI */
static BOOL move_a(const char *s, const char *d, DWORD f)
{
    DWORD e; int o = s ? rexu_osfile(2, s, d, f) : 0;     /* Windows' own file stays */
    if (o) return o > 0;
    if (!d) {                                   /* delete at restart */
        if (f & 4 /* DELAY_UNTIL_REBOOT */) {
            if (rexboot9(NULL, s)) return TRUE;
            if (GetFileAttributesA(s) != 0xFFFFFFFFUL) SetLastError(ERROR_ACCESS_DENIED);
            return FALSE;
        }
        return DeleteFileA(s);
    }
    if (GetFileAttributesA(s) == 0xFFFFFFFFUL) return FALSE;
    if (MoveFileA(s, d)) return TRUE;
    e = GetLastError();
    if (f & 1 /* REPLACE_EXISTING */) {
        DWORD at = GetFileAttributesA(d);
        if (at != 0xFFFFFFFFUL) {
            char keep[MAX_PATH], dir[MAX_PATH]; int i, n = lstrlenA(d);
            if ((at & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_READONLY)) || n >= MAX_PATH || !lstrcmpiA(s, d)) { SetLastError(ERROR_ACCESS_DENIED); return !lstrcmpiA(s, d); }
            /* the file that is there gets another name first, and it back when nothing comes in its place */
            for (i = n; i > 0 && d[i - 1] != '\\' && d[i - 1] != '/' && d[i - 1] != ':'; i--) ;
            for (n = 0; n < i; n++) dir[n] = d[n]; dir[n] = 0;
            if (!GetTempFileNameA(n ? dir : ".", "mfx", 0, keep)) return FALSE;
            DeleteFileA(keep);
            if (!MoveFileA(d, keep)) { e = GetLastError(); if ((f & 4) && rexboot9(d, s)) return TRUE; SetLastError(e); return FALSE; }        /* in use: at the next start, if that will do */
            if (MoveFileA(s, d) || ((f & 2) && CopyFileA(s, d, FALSE) && (DeleteFileA(s), 1))) { DeleteFileA(keep); return TRUE; }
            e = GetLastError(); DeleteFileA(d); MoveFileA(keep, d); SetLastError(e);
            return FALSE;
        }
    }
    if ((f & 2 /* COPY_ALLOWED */) && CopyFileA(s, d, TRUE)) { DeleteFileA(s); return TRUE; }
    SetLastError(e);
    return FALSE;
}

U BOOL WINAPI rexu_MoveFileExW(LPCWSTR s, LPCWSTR d, DWORD f)
{ char x[MAX_PATH * 2], y[MAX_PATH * 2]; BOOL r = move_a(pa(s, x, sizeof x), pa(d, y, sizeof y), f);
  if (!r) rexu_ftrace("MoveFileExW", s ? x : NULL, d ? y : NULL);
  return r; }
U BOOL WINAPI rexu_MoveFileWithProgressW(LPCWSTR s, LPCWSTR d, void *prog, LPVOID data, DWORD f)
{ (void)prog; (void)data; return rexu_MoveFileExW(s, d, f); }

/* toolhelp: PROCESSENTRY32W differs from the A form only in szExeFile */
typedef struct { DWORD dwSize, cntUsage, th32ProcessID; ULONG_PTR th32DefaultHeapID;
                 DWORD th32ModuleID, cntThreads, th32ParentProcessID; LONG pcPriClassBase;
                 DWORD dwFlags; CHAR szExeFile[MAX_PATH]; } REX_PEA;
typedef struct { DWORD dwSize, cntUsage, th32ProcessID; ULONG_PTR th32DefaultHeapID;
                 DWORD th32ModuleID, cntThreads, th32ParentProcessID; LONG pcPriClassBase;
                 DWORD dwFlags; WCHAR szExeFile[MAX_PATH]; } REX_PEW;
typedef BOOL (WINAPI *P_P32)(HANDLE, REX_PEA *);

/* REXSHIM's function when it is loaded: it also shows the program process
 * ids of the Windows NT kind (src/common/rexpid.h).  Without REXSHIM the
 * system's ANSI walk is converted here; Windows 9x continues a walk from the
 * entry it is handed, so the caller's entry goes in as it came out. */
static BOOL p32(const char *fn, const char *fnw, HANDLE h, REX_PEW *w)
{
    typedef BOOL (WINAPI *P_W)(HANDLE, REX_PEW *);
    HMODULE sh = GetModuleHandleA("REXSHIM.DLL");
    P_W fw = sh ? (P_W)GetProcAddress(sh, fnw) : NULL;
    P_P32 f = (P_P32)up("KERNEL32.DLL", fn);
    REX_PEA a;
    if (fw) return fw(h, w);
    if (!f || !w) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    memcpy(&a, w, offsetof(REX_PEA, szExeFile));
    WideCharToMultiByte(CP_ACP, 0, w->szExeFile, -1, a.szExeFile, MAX_PATH, NULL, NULL); a.szExeFile[MAX_PATH - 1] = 0;
    a.dwSize = sizeof a;
    if (!f(h, &a)) return FALSE;
    memcpy(w, &a, offsetof(REX_PEA, szExeFile));
    w->dwSize = sizeof *w;
    aw(a.szExeFile, w->szExeFile, MAX_PATH);
    return TRUE;
}
U BOOL WINAPI rexu_Process32FirstW(HANDLE h, void *w) { return p32("Process32First", "Process32FirstW", h, (REX_PEW *)w); }
U BOOL WINAPI rexu_Process32NextW(HANDLE h, void *w) { return p32("Process32Next", "Process32NextW", h, (REX_PEW *)w); }

U DWORD WINAPI rexu_GetShortPathNameW(LPCWSTR l, LPWSTR s, DWORD n)
{
    char a[MAX_PATH * 2], b[MAX_PATH * 2]; DWORD r;
    r = GetShortPathNameA(pa(l, a, sizeof a), b, sizeof b);
    if (!r || r >= sizeof b) return r;
    if (s && n > r) { aw(b, s, (int)n); return (DWORD)wlen(s); }
    return r + 1;
}

U DWORD WINAPI rexu_GetLongPathNameW(LPCWSTR s, LPWSTR l, DWORD n)
{
    typedef DWORD (WINAPI *P)(LPCSTR, LPSTR, DWORD);
    P f = (P)up("KERNEL32.DLL", "GetLongPathNameA");          /* 98+ */
    char a[MAX_PATH * 2], b[MAX_PATH * 2]; DWORD r;
    pa(s, a, sizeof a);
    if (f) r = f(a, b, sizeof b);
    else { lstrcpyA(b, a); r = (DWORD)lstrlenA(b); }              /* 95: as given */
    if (!r || r >= sizeof b) return r;
    if (l && n > r) { aw(b, l, (int)n); return (DWORD)wlen(l); }
    return r + 1;
}

U UINT WINAPI rexu_GetSystemDirectoryW(LPWSTR w, UINT n)
{ char a[MAX_PATH]; UINT r = GetSystemDirectoryA(a, sizeof a); if (!r) return 0;
  if (w && n > r) { aw(a, w, (int)n); return (UINT)wlen(w); } return r + 1; }
U UINT WINAPI rexu_GetWindowsDirectoryW(LPWSTR w, UINT n)
{ char a[MAX_PATH]; UINT r = GetWindowsDirectoryA(a, sizeof a); if (!r) return 0;
  if (w && n > r) { aw(a, w, (int)n); return (UINT)wlen(w); } return r + 1; }
U UINT WINAPI rexu_GetTempFileNameW(LPCWSTR p, LPCWSTR pre, UINT u, LPWSTR out)
{ char a[MAX_PATH], b[16], c[MAX_PATH]; UINT r = GetTempFileNameA(pa(p, a, sizeof a), wa(pre, b, sizeof b), u, c);
  if (r) aw(c, out, MAX_PATH); return r; }
U UINT WINAPI rexu_GetDriveTypeW(LPCWSTR r)
{ char a[MAX_PATH]; return GetDriveTypeA(pa(r, a, sizeof a)); }
U BOOL WINAPI rexu_GetVolumeInformationW(LPCWSTR r, LPWSTR vn, DWORD vns, LPDWORD ser, LPDWORD mcl,
                                         LPDWORD fl, LPWSTR fs, DWORD fss)
{
    char a[MAX_PATH], v[MAX_PATH], f[MAX_PATH];
    if (!GetVolumeInformationA(pa(r, a, sizeof a), v, sizeof v, ser, mcl, fl, f, sizeof f)) return FALSE;
    aw(v, vn, (int)vns); aw(f, fs, (int)fss);
    return TRUE;
}

/* ======================================================================== */
/*  advapi32                                                                */
/* ======================================================================== */
U BOOL WINAPI rexu_GetUserNameW(LPWSTR w, LPDWORD n)
{
    char a[256]; DWORD na = sizeof a;
    if (!rexl_user_name(a, &na)) return FALSE;
    na = (DWORD)MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0);
    if (!w || *n < na) { *n = na; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    aw(a, w, (int)*n); *n = na;
    return TRUE;
}

U LONG WINAPI rexu_RegDeleteKeyW(HKEY k, LPCWSTR s)
{ char a[MAX_PATH]; return RegDeleteKeyA(k, wa(s, a, sizeof a)); }
U LONG WINAPI rexu_RegDeleteValueW(HKEY k, LPCWSTR s)
{ char a[MAX_PATH]; return RegDeleteValueA(k, wa(s, a, sizeof a)); }

U LONG WINAPI rexu_RegEnumKeyExW(HKEY k, DWORD i, LPWSTR name, LPDWORD cname, LPDWORD res,
                                 LPWSTR cls, LPDWORD ccls, PFILETIME ft)
{
    char a[MAX_PATH], c[MAX_PATH]; DWORD na = sizeof a, nc = sizeof c; LONG r;
    (void)res;
    r = RegEnumKeyExA(k, i, a, &na, NULL, cls ? c : NULL, cls ? &nc : NULL, ft);
    if (r) return r;
    if (*cname <= na) return ERROR_MORE_DATA;
    aw(a, name, (int)*cname); *cname = (DWORD)wlen(name);
    if (cls && ccls) { aw(c, cls, (int)*ccls); *ccls = (DWORD)wlen(cls); }
    return ERROR_SUCCESS;
}

U LONG WINAPI rexu_RegEnumValueW(HKEY k, DWORD i, LPWSTR name, LPDWORD cname, LPDWORD res,
                                 LPDWORD type, LPBYTE data, LPDWORD cdata)
{
    char a[MAX_PATH * 2]; DWORD na, t = 0, nd = 0, need; LONG r; BYTE *tmp = NULL; int n, k2;
    (void)res;
    if (data && !cdata) return ERROR_INVALID_PARAMETER;
    for (n = 0; ; n++) {                                    /* the data is read whenever its size is asked for: text has another one in UTF-16 */
        DWORD room = nd;
        na = sizeof a;
        r = RegEnumValueA(k, i, a, &na, NULL, &t, tmp, cdata ? &nd : NULL);
        if (!cdata || (r != ERROR_SUCCESS && r != ERROR_MORE_DATA) || (tmp && r == ERROR_SUCCESS) || n == 4) break;
        if (tmp) LocalFree(tmp);
        if (nd <= room) nd = room * 2;
        nd += 64; tmp = (BYTE *)LocalAlloc(LPTR, nd);
        if (!tmp) return ERROR_OUTOFMEMORY;
    }
    if (r == ERROR_SUCCESS) {
        k2 = MultiByteToWideChar(CP_ACP, 0, a, (int)na, NULL, 0);
        if (*cname <= (DWORD)k2) r = ERROR_MORE_DATA;
        else { if (k2) MultiByteToWideChar(CP_ACP, 0, a, (int)na, name, k2); name[k2] = 0; *cname = (DWORD)k2; }
        if (type) *type = t;
        if (cdata) {
            int text = t == REG_SZ || t == REG_EXPAND_SZ || t == REG_MULTI_SZ;
            need = text && nd ? (DWORD)MultiByteToWideChar(CP_ACP, 0, (char *)tmp, (int)nd, NULL, 0) * 2 : nd;
            if (data && r == ERROR_SUCCESS) {
                if (*cdata < need) r = ERROR_MORE_DATA;
                else if (text) { if (nd) MultiByteToWideChar(CP_ACP, 0, (char *)tmp, (int)nd, (LPWSTR)data, (int)(need / 2)); }
                else memcpy(data, tmp, nd);
            }
            *cdata = need;
        }
    }
    if (tmp) LocalFree(tmp);
    return r;
}
U LONG WINAPI rexu_RegQueryInfoKeyW(HKEY k, LPWSTR cls, LPDWORD ccls, LPDWORD res, LPDWORD sk,
                                    LPDWORD msk, LPDWORD mcl, LPDWORD vals, LPDWORD mvn,
                                    LPDWORD mvl, LPDWORD sd, PFILETIME ft)
{
    char c[MAX_PATH]; DWORD nc = sizeof c; LONG r;
    (void)res;
    r = RegQueryInfoKeyA(k, cls ? c : NULL, cls ? &nc : NULL, NULL, sk, msk, mcl, vals, mvn, mvl, sd, ft);
    if (r == ERROR_SUCCESS && cls && ccls) { aw(c, cls, (int)*ccls); *ccls = (DWORD)wlen(cls); }
    if (mvl) *mvl *= 2;                /* string data doubles in size */
    return r;
}

/* Windows 9x has no security descriptors and no account database */
U BOOL WINAPI rexu_GetFileSecurityW(LPCWSTR f, DWORD i, PVOID sd, DWORD n, LPDWORD need)
{ (void)f;(void)i;(void)sd;(void)n; if (need) *need = 0; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
U BOOL WINAPI rexu_SetFileSecurityW(LPCWSTR f, DWORD i, PVOID sd)
{ (void)f;(void)i;(void)sd; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
U BOOL WINAPI rexu_LookupAccountNameW(LPCWSTR s, LPCWSTR a, PVOID sid, LPDWORD cs, LPWSTR d, LPDWORD cd, PVOID use)
{ (void)s;(void)a;(void)sid;(void)cs;(void)d;(void)cd;(void)use; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
U BOOL WINAPI rexu_LookupPrivilegeValueW(LPCWSTR s, LPCWSTR n, PLUID l)
{ (void)s;(void)n;(void)l; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }

/* ======================================================================== */
/*  gdi32                                                                   */
/* ======================================================================== */
static void lf_w2a(const LOGFONTW *w, LOGFONTA *a)
{
    memcpy(a, w, offsetof(LOGFONTA, lfFaceName));
    wa(w->lfFaceName, a->lfFaceName, LF_FACESIZE);
}
U HFONT WINAPI rexu_CreateFontIndirectW(const LOGFONTW *w)
{ LOGFONTA a; if (!w) return NULL; lf_w2a(w, &a); rexface_lf(&a); return CreateFontIndirectA(&a); }

U BOOL WINAPI rexu_GetTextExtentPoint32W(HDC dc, LPCWSTR s, int n, LPSIZE sz)
{
    typedef BOOL (WINAPI *P)(HDC, LPCWSTR, int, LPSIZE);
    static P sys; static int asked;
    char a[2048]; int l;
    if (!asked) { asked = 1; sys = (P)uni_real("GDI32.DLL", "GetTextExtentPoint32W"); }
    if (sys) return sys(dc, s, n, sz);
    l = WideCharToMultiByte(CP_ACP, 0, s, n, a, sizeof a, NULL, NULL);
    return GetTextExtentPoint32A(dc, a, l, sz);
}

/* A bitmap font that GDI makes bold.  Windows 9x makes it so for the kind of
 * device it is first used on, and keeps that for all: measured on 98, text on
 * a DIB section comes out thin when a display bitmap had the font before, and
 * too fat the other way round (Firefox 13's bold words).  Here the light font
 * is drawn twice, one dot apart, which is the same everywhere.  -1: not done */
typedef BOOL (WINAPI *P_ETO3)(HDC, int, int, UINT, const RECT *, LPCWSTR, UINT, const INT *);
#define BOLD3 16
static int bold3(P_ETO3 sys, HDC dc, int x, int y, UINT o, const RECT *r, LPCWSTR s, UINT n, const INT *dx, const TEXTMETRICA *tm)
{
    static struct { LOGFONTA l; HFONT f; } tw[BOLD3]; static int next; static CRITICAL_SECTION cs; static int cs_made; static LONG making;
    LOGFONTA l; HGDIOBJ old; HFONT f = NULL; INT b[512]; UINT i, al = GetTextAlign(dc); int w, bk, ok;
    if (tm->tmOverhang < 1 || tm->tmWeight <= FW_MEDIUM || tm->tmItalic || n > 512 || (al & (TA_UPDATECP | TA_RTLREADING)) || GetMapMode(dc) != MM_TEXT) return -1;
    memset(&l, 0, sizeof l);
    if (!GetObjectA(GetCurrentObject(dc, OBJ_FONT), sizeof l, &l) || l.lfEscapement || l.lfWidth) return -1;
    if (!cs_made) { while (InterlockedExchange((LONG *)&making, 1)) Sleep(0); if (!cs_made) { InitializeCriticalSection(&cs); cs_made = 1; } making = 0; }
    l.lfWeight = FW_NORMAL;
    EnterCriticalSection(&cs);
    for (i = 0; i < BOLD3 && !f; i++) if (tw[i].f && !memcmp(&tw[i].l, &l, sizeof l)) f = tw[i].f;
    if (!f && (f = CreateFontIndirectA(&l)) != NULL) {
        if (tw[next].f) DeleteObject(tw[next].f);              /* (one that is selected somewhere stays: the call fails) */
        tw[next].l = l; tw[next].f = f; next = (next + 1) % BOLD3;
    }
    old = f ? SelectObject(dc, f) : NULL;
    if (!old) { LeaveCriticalSection(&cs); return -1; }
    for (i = 0; i < n; i++) {
        if (dx) b[i] = dx[i];
        else { char c[2]; w = 0; if (WideCharToMultiByte(CP_ACP, 0, s + i, 1, c, 2, NULL, NULL) == 1) GetCharWidthA(dc, (BYTE)c[0], (BYTE)c[0], &w); b[i] = w + 1; }
    }
    bk = GetBkMode(dc);
    ok = sys(dc, x, y, o, r, s, n, b);
    if (ok) { SetBkMode(dc, TRANSPARENT); ok = sys(dc, x + 1, y, o & ~(UINT)ETO_OPAQUE, r, s, n, b); SetBkMode(dc, bk); }
    SelectObject(dc, old);
    LeaveCriticalSection(&cs);
    return ok;
}

U BOOL WINAPI rexu_ExtTextOutW(HDC dc, int x, int y, UINT o, const RECT *r, LPCWSTR s, UINT n, const INT *dx)
{
    /* Windows 95 has a real ExtTextOutW: any Unicode character of a TrueType
     * font, and ETO_GLYPH_INDEX strings (what Firefox draws all text with -
     * converted to ANSI they came out as nothing) */
    typedef BOOL (WINAPI *P)(HDC, int, int, UINT, const RECT *, LPCWSTR, UINT, const INT *);
    static P sys; static int asked;
    char a[2048]; int l;
    typedef int (WINAPI *PX)(HDC, int, int, UINT, const RECT *, const WORD *, UINT, const INT *);
    static PX xf;
    if (!asked) {
        HMODULE sh = GetModuleHandleA("REXSHIM.DLL");
        asked = 1; sys = (P)uni_real("GDI32.DLL", "ExtTextOutW");
        if (sh) xf = (PX)GetProcAddress(sh, "RexXformText");
    }
    if (o & 0x2000 /* ETO_PDY, Windows 2000: distances in pairs, see REXSHIM's shimapi18.c */) {
        INT b[512]; UINT i, up = 0; BOOL ok = TRUE;
        o &= ~0x2000U;
        if (!dx || n > 512) return rexu_ExtTextOutW(dc, x, y, o, r, s, n, NULL);
        for (i = 0; i < n; i++) { b[i] = dx[2 * i]; if (dx[2 * i + 1]) up = 1; }
        if (!up) return rexu_ExtTextOutW(dc, x, y, o, r, s, n, b);
        if (r && (o & ETO_OPAQUE)) { ExtTextOutA(dc, x, y, ETO_OPAQUE, r, "", 0, NULL); o &= ~(UINT)ETO_OPAQUE; }
        for (i = 0; i < n; i++) { if (!rexu_ExtTextOutW(dc, x, y, o, r, s + i, 1, NULL)) ok = FALSE; x += dx[2 * i]; y -= dx[2 * i + 1]; }
        return ok;
    }
    /* glyphs under a rotating world transform, which this GDI does not have
     * (REXSHIM, shimapi27.c) */
    if (xf && (o & 0x0010 /* ETO_GLYPH_INDEX */)) {
        l = xf(dc, x, y, o, r, (const WORD *)s, n, dx);
        if (l != -1) return (BOOL)l;
    }
    /* a font that is no TrueType one (MS Sans Serif) has no glyph indices:
     * REXSHIM's GetGlyphIndices gives its characters, and so they are drawn
     * (measured on Windows 95: with the flag this GDI draws both bytes of each
     * one, a bar after every letter - the ReactOS RichEdit, licence text of
     * Notepad++'s installer) */
    if (sys && s && n) {
        TEXTMETRICA tm;
        if (GetTextMetricsA(dc, &tm) && !(tm.tmPitchAndFamily & TMPF_TRUETYPE)) {
            o &= ~0x0010U;
            if ((l = bold3(sys, dc, x, y, o, r, s, n, dx, &tm)) != -1) return (BOOL)l;
        }
    }
    if (sys) return sys(dc, x, y, o, r, s, n, dx);
    l = WideCharToMultiByte(CP_ACP, 0, s, (int)n, a, sizeof a, NULL, NULL);
    /* per-character advances still apply one-to-one for SBCS code pages */
    return ExtTextOutA(dc, x, y, o, r, a, (UINT)l, (l == (int)n) ? dx : NULL);
}

/* ======================================================================== */
/*  shell32                                                                 */
/* ======================================================================== */
U BOOL WINAPI rexu_SHGetPathFromIDListW(const void *pidl, LPWSTR w)
{
    typedef BOOL (WINAPI *P)(const void *, LPSTR);
    P f = (P)up("SHELL32.DLL", "SHGetPathFromIDListA");
    char a[MAX_PATH];
    if (!f || !f(pidl, a)) { if (w) w[0] = 0; return FALSE; }
    aw(a, w, MAX_PATH);
    return TRUE;
}

U BOOL WINAPI rexu_SHGetSpecialFolderPathW(HWND h, LPWSTR w, int csidl, BOOL create)
{
    typedef BOOL (WINAPI *P1)(HWND, LPSTR, int, BOOL);
    typedef LONG (WINAPI *P2)(HWND, int, void **);
    typedef BOOL (WINAPI *P3)(const void *, LPSTR);
    P1 f1 = (P1)up("SHELL32.DLL", "SHGetSpecialFolderPathA");
    P2 f2 = (P2)up("SHELL32.DLL", "SHGetSpecialFolderLocation");
    P3 f3 = (P3)up("SHELL32.DLL", "SHGetPathFromIDListA");
    char a[MAX_PATH]; void *pidl = NULL;
    a[0] = 0;
    if (f1 && f1(h, a, csidl, create)) { aw(a, w, MAX_PATH); return TRUE; }
    if (f2 && f3 && f2(h, csidl & 0xFF, &pidl) >= 0 && pidl && f3(pidl, a)) {
        aw(a, w, MAX_PATH);
        return TRUE;                   /* (the pidl is left for the shell allocator) */
    }
    {   /* folders the shell of 95 and 98 has no number for - local and common Application Data, Program Files, Windows, ... - :
         * REXSHIM's SHGetFolderPath knows them (shimapi10.c).  Mozilla's set-ups ask here and got an empty name */
        typedef HRESULT (WINAPI *P4)(HWND, int, HANDLE, DWORD, LPSTR); HMODULE m = GetModuleHandleA("REXSHIM.DLL"); P4 f4 = m ? (P4)GetProcAddress(m, "SHGetFolderPathA") : NULL;
        if (f4 && f4(h, (csidl & 0xFF) | (create ? 0x8000 : 0), NULL, 0, a) == S_OK && a[0]) { aw(a, w, MAX_PATH); return TRUE; }
    }
    return FALSE;
}

typedef struct { HICON hIcon; int iIcon; DWORD dwAttributes; char szDisplayName[MAX_PATH];
                 char szTypeName[80]; } REX_SFIA;
typedef struct { HICON hIcon; int iIcon; DWORD dwAttributes; WCHAR szDisplayName[MAX_PATH];
                 WCHAR szTypeName[80]; } REX_SFIW;

U DWORD_PTR WINAPI rexu_SHGetFileInfoW(LPCWSTR p, DWORD attr, void *psfi, UINT cb, UINT fl)
{
    typedef DWORD_PTR (WINAPI *P)(LPCSTR, DWORD, REX_SFIA *, UINT, UINT);
    HMODULE shim = GetModuleHandleA("REXSHIM.DLL");                /* its answer has an image list the program's common controls can read (shimapi241.c) */
    P f = shim ? (P)GetProcAddress(shim, "SHGetFileInfoA") : NULL;
    char a[MAX_PATH * 2]; REX_SFIA sa; DWORD_PTR r;
    LPCSTR pa = (fl & 0x8 /* SHGFI_PIDL */) ? (LPCSTR)p : wa(p, a, sizeof a);
    (void)cb;
    if (!f) f = (P)up("SHELL32.DLL", "SHGetFileInfoA");
    if (!f) return 0;
    memset(&sa, 0, sizeof sa);
    r = f(pa, attr, psfi ? &sa : NULL, psfi ? sizeof sa : 0, fl);
    if (psfi) {
        REX_SFIW *w = (REX_SFIW *)psfi;
        w->hIcon = sa.hIcon; w->iIcon = sa.iIcon; w->dwAttributes = sa.dwAttributes;
        aw(sa.szDisplayName, w->szDisplayName, MAX_PATH);
        aw(sa.szTypeName, w->szTypeName, 80);
    }
    return r;
}

typedef struct { HWND hwnd; UINT wFunc; LPCSTR pFrom, pTo; WORD fFlags; BOOL aborted;
                 LPVOID hNameMappings; LPCSTR lpszProgressTitle; } REX_SFOA;
typedef struct { HWND hwnd; UINT wFunc; LPCWSTR pFrom, pTo; WORD fFlags; BOOL aborted;
                 LPVOID hNameMappings; LPCWSTR lpszProgressTitle; } REX_SFOW;

U int WINAPI rexu_SHFileOperationW(void *op)
{
    typedef int (WINAPI *P)(REX_SFOA *);
    P f = (P)up("SHELL32.DLL", "SHFileOperationA");
    REX_SFOW *w = (REX_SFOW *)op;
    REX_SFOA a;
    char from[8192], to[8192], title[MAX_PATH];
    int r;
    if (!f || !w) return ERROR_CALL_NOT_IMPLEMENTED;
    a.hwnd = w->hwnd; a.wFunc = w->wFunc; a.fFlags = w->fFlags; a.aborted = FALSE;
    a.hNameMappings = NULL;
    a.pFrom = walist(w->pFrom, from, sizeof from);
    a.pTo = (w->fFlags & 0x0001 /* FOF_MULTIDESTFILES */) ? walist(w->pTo, to, sizeof to)
                                                          : wa(w->pTo, to, sizeof to);
    a.lpszProgressTitle = wa(w->lpszProgressTitle, title, sizeof title);
    r = f(&a);
    w->aborted = a.aborted;
    return r;
}

typedef struct { HWND hwndOwner; const void *pidlRoot; LPSTR pszDisplayName; LPCSTR lpszTitle;
                 UINT ulFlags; void *lpfn; LPARAM lParam; int iImage; } REX_BIA;
typedef struct { HWND hwndOwner; const void *pidlRoot; LPWSTR pszDisplayName; LPCWSTR lpszTitle;
                 UINT ulFlags; void *lpfn; LPARAM lParam; int iImage; } REX_BIW;

U void *WINAPI rexu_SHBrowseForFolderW(void *bi)
{
    typedef void *(WINAPI *P)(REX_BIA *);
    P f = (P)up("SHELL32.DLL", "SHBrowseForFolderA");
    REX_BIW *w = (REX_BIW *)bi;
    REX_BIA a; char disp[MAX_PATH], title[512]; void *r;
    if (!f || !w) return NULL;
    a.hwndOwner = w->hwndOwner; a.pidlRoot = w->pidlRoot; a.pszDisplayName = disp;
    a.lpszTitle = wa(w->lpszTitle, title, sizeof title);
    a.ulFlags = w->ulFlags; a.lpfn = w->lpfn; a.lParam = w->lParam;
    disp[0] = 0;
    r = f(&a);
    if (w->pszDisplayName) aw(disp, w->pszDisplayName, MAX_PATH);
    w->iImage = a.iImage;
    return r;
}

typedef struct { DWORD cbSize; ULONG fMask; HWND hwnd; LPCSTR lpVerb, lpFile, lpParameters, lpDirectory;
                 int nShow; HINSTANCE hInstApp; void *lpIDList; LPCSTR lpClass; HKEY hkeyClass;
                 DWORD dwHotKey; HANDLE hIcon; HANDLE hProcess; } REX_SEIA;
typedef struct { DWORD cbSize; ULONG fMask; HWND hwnd; LPCWSTR lpVerb, lpFile, lpParameters, lpDirectory;
                 int nShow; HINSTANCE hInstApp; void *lpIDList; LPCWSTR lpClass; HKEY hkeyClass;
                 DWORD dwHotKey; HANDLE hIcon; HANDLE hProcess; } REX_SEIW;

U BOOL WINAPI rexu_ShellExecuteExW(void *sei)
{
    typedef BOOL (WINAPI *P)(REX_SEIA *);
    P f = (P)up("SHELL32.DLL", "ShellExecuteExA");
    REX_SEIW *w = (REX_SEIW *)sei;
    REX_SEIA a;
    char vb[64], fl[MAX_PATH * 2], pr[2048], dr[MAX_PATH * 2], cl[256];
    BOOL r;
    if (!f || !w) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    memcpy(&a, w, sizeof a);
    a.cbSize = sizeof a;
    a.lpVerb = wa(w->lpVerb, vb, sizeof vb);
    a.lpFile = wa(w->lpFile, fl, sizeof fl);
    a.lpParameters = wa(w->lpParameters, pr, sizeof pr);
    a.lpDirectory = wa(w->lpDirectory, dr, sizeof dr);
    a.lpClass = (w->fMask & 0x1 /* SEE_MASK_CLASSNAME */) ? wa(w->lpClass, cl, sizeof cl) : NULL;
    r = f(&a);
    w->hInstApp = a.hInstApp;
    w->hProcess = a.hProcess;
    return r;
}

U UINT WINAPI rexu_ExtractIconExW(LPCWSTR f, int i, HICON *lg, HICON *sm, UINT n)
{
    typedef UINT (WINAPI *P)(LPCSTR, int, HICON *, HICON *, UINT);
    P p = (P)up("SHELL32.DLL", "ExtractIconExA");
    char a[MAX_PATH * 2];
    return p ? p(wa(f, a, sizeof a), i, lg, sm, n) : 0;
}
