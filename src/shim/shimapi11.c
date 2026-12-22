/*
 * shimapi11.c - RetroExtender missing-API implementations, batch 11
 * by ages2001
 *
 * NT 3.1 / 3.5 / 3.51 and Windows 95 RTM: whole DLLs and NT 4-era calls the
 * oldest systems lack, with real implementations wherever the work can be
 * done with what they do have (each function first uses the host's own
 * export when there is one, so a DLL repointed here never loses features):
 *
 *   kernel32  NT 3.1: GetVersionExA/W, Free/GetEnvironmentStrings*,
 *             DisableThreadLibraryCalls, FreeLibraryAndExitThread,
 *             Get/SetHandleInformation, affinity, Heap* extras, IsValidLocale,
 *             GetDate/TimeFormatA, SystemTimeToTzSpecificLocalTime,
 *             AreFileApisANSI, GetShortPathNameW, user-mode I/O completion
 *             ports (Create/Get/PostQueuedCompletionStatus: packets posted by
 *             the program; no file-handle association)
 *             NT 3.5x / 95: CancelIo, CopyFileExW, GetDiskFreeSpaceExW,
 *             GetFileAttributesExA/W, FindFirstFileExW, GetLongPathNameW,
 *             SignalObjectAndWait, VirtualAllocEx/FreeEx (own process),
 *             SetCriticalSectionSpinCount, SetThreadIdealProcessor,
 *             SetThreadExecutionState, GetSystemPowerStatus,
 *             (Toolhelp: shimapi29.c)
 *   ntdll     RtlNtStatusToDosError
 *   shlwapi   the Path* / StrStrIW functions Firefox uses
 *   ole32     COM memory, GUID strings, CoInitialize(Ex), PropVariant*
 *   oleaut32  BSTR and VARIANT basics
 *   ws2_32    Winsock 2 extras over Winsock 1.1 (WSOCK32): WSASocketW,
 *             getaddrinfo / getnameinfo / freeaddrinfo (IPv4 via
 *             gethostbyname), WSAIoctl, WSCGetProviderPath
 *   msimg32   GradientFill (rectangles)
 *   userenv   Create/DestroyEnvironmentBlock
 *   user32    NT 3.1: GetSysColorBrush, LoadImageW, FindWindowExW,
 *             MessageBoxIndirectW
 *   shell32   NT 3.5: ShellExecuteExW, SHGetSpecialFolderLocation,
 *             SHGetPathFromIDListW, SHGetFileInfoW, SHFileOperationW,
 *             SHChangeNotify, SHBrowseForFolderW
 *   advapi32  CryptoAPI where absent (NT 3.x, 95): providers unavailable;
 *             ImpersonateLoggedOnUser, DuplicateTokenEx, Get/SetSecurityInfo
 *   comctl32  ImageList_Create/AddMasked/Destroy (NT 3.5's comctl32)
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#define REXAPI
static FARPROC p11(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = LoadLibraryA(dll);
    return m ? GetProcAddress(m, fn) : NULL;
}
static FARPROC host11(const char *dll, const char *fn)
{   /* the host's export, never REXSHIM's own (which would recurse) */
    FARPROC f = p11(dll, fn);
    HMODULE self = GetModuleHandleA("REXSHIM.DLL");
    MEMORY_BASIC_INFORMATION mi;
    if (f && self && VirtualQuery((LPCVOID)f, &mi, sizeof mi) && mi.AllocationBase == (PVOID)self) return NULL;
    return f;
}
static int is_nt11(void) { return (GetVersion() & 0x80000000UL) == 0; }
static char *wa11(LPCWSTR w, char *b, int n)
{
    if (!w) return NULL;
    if (!WideCharToMultiByte(CP_ACP, 0, w, -1, b, n, NULL, NULL)) b[0] = 0;
    return b;
}
/* a path for the ANSI functions of Windows 9x: the device-path prefix
 * ("\\?\C:\..." and "\\?\UNC\server\...") goes, 9x does not know it and
 * answers ERROR_ACCESS_DENIED.  Firefox's QuotaManager names every file that
 * way (dom.quotaManager.useDOSDevicePathSyntax): GetFileAttributesExW failed
 * for each one, IndexedDB stopped with UnknownErr (ActorsParent.cpp:557). */
static char *pa11(LPCWSTR w, char *b, int n)
{
    char *r = wa11(w, b, n);
    if (r && r[0] == '\\' && r[1] == '\\' && r[2] == '?' && r[3] == '\\') {
        int unc = (r[4] == 'U' || r[4] == 'u') && (r[5] == 'N' || r[5] == 'n') && (r[6] == 'C' || r[6] == 'c') && r[7] == '\\';
        if (unc) memmove(r + 1, r + 7, strlen(r + 7) + 1);         /* \\?\UNC\srv -> \\srv */
        else if (r[4] && r[5] == ':') memmove(r, r + 4, strlen(r + 4) + 1);
    }
    return r;
}
static void aw11(const char *a, LPWSTR w, int n)
{
    if (!w || n <= 0) return;
    if (!MultiByteToWideChar(CP_ACP, 0, a ? a : "", -1, w, n)) w[0] = 0;
}
static WCHAR up11ci(WCHAR c) { return (WCHAR)(c >= 'a' && c <= 'z' ? c - 32 : c); }
static int wl11(LPCWSTR s) { int n = 0; if (s) while (s[n]) n++; return n; }
static void wcp11(LPWSTR d, LPCWSTR s, int n) { int i; for (i = 0; i < n - 1 && s[i]; i++) d[i] = s[i]; if (n > 0) d[i] = 0; }

/* ======================================================================== */
/*  kernel32 - NT 3.1                                                       */
/* ======================================================================== */
REXAPI BOOL WINAPI rex_GetVersionExA(LPOSVERSIONINFOA v)
{
    DWORD g = GetVersion();
    if (!v || v->dwOSVersionInfoSize < sizeof(OSVERSIONINFOA)) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    v->dwMajorVersion = LOBYTE(LOWORD(g));
    v->dwMinorVersion = HIBYTE(LOWORD(g));
    v->dwBuildNumber = (g & 0x80000000UL) ? 0 : (HIWORD(g) & 0x7FFF);
    v->dwPlatformId = (g & 0x80000000UL) ? 1 : 2;
    if (v->dwMajorVersion == 3 && v->dwMinorVersion == 10 && !v->dwBuildNumber) v->dwBuildNumber = 528;
    v->szCSDVersion[0] = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetVersionExW(LPOSVERSIONINFOW v)
{
    OSVERSIONINFOA a;
    if (!v || v->dwOSVersionInfoSize < sizeof(OSVERSIONINFOW)) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
    a.dwOSVersionInfoSize = sizeof a;
    rex_GetVersionExA(&a);
    v->dwMajorVersion = a.dwMajorVersion; v->dwMinorVersion = a.dwMinorVersion;
    v->dwBuildNumber = a.dwBuildNumber; v->dwPlatformId = a.dwPlatformId;
    v->szCSDVersion[0] = 0;
    return TRUE;
}

REXAPI LPWCH WINAPI rex_GetEnvironmentStringsW(void)
{
    typedef LPCH (WINAPI *P)(void);
    P g = (P)host11("KERNEL32.DLL", "GetEnvironmentStringsA");
    LPCH a; int n = 0; LPWCH w;
    if (!g) g = (P)host11("KERNEL32.DLL", "GetEnvironmentStrings");
    a = g ? g() : NULL;
    if (!a) return NULL;
    /* (Windows NT 3.1 has only GetEnvironmentStrings; it returns an ANSI
     * block - measured with ENVTEST, docs/img/envtest-nt31.txt) */
    while (a[n] || a[n + 1]) n++;
    n += 2;
    w = (LPWCH)HeapAlloc(GetProcessHeap(), 0, n * sizeof(WCHAR));
    if (w) MultiByteToWideChar(CP_ACP, 0, a, n, w, n);
    return w;
}
REXAPI BOOL WINAPI rex_FreeEnvironmentStringsW(LPWCH p) { return p ? HeapFree(GetProcessHeap(), 0, p) : TRUE; }
/* The ANSI form, which Windows NT 3.1 lacks as well: a copy on the heap
 * (rex_FreeEnvironmentStringsA frees it; a block that is not from this
 * heap - the process's own - is left alone). */
REXAPI LPCH WINAPI rex_GetEnvironmentStringsA(void)
{
    typedef LPCH (WINAPI *P)(void);
    P g = (P)host11("KERNEL32.DLL", "GetEnvironmentStringsA");
    LPWCH w; LPCH a; int n = 0, k;
    if (g) return g();
    w = rex_GetEnvironmentStringsW();
    if (!w) return NULL;
    while (w[n] || w[n + 1]) n++;
    n += 2;
    k = WideCharToMultiByte(CP_ACP, 0, w, n, NULL, 0, NULL, NULL);
    a = k > 0 ? (LPCH)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)k + 2) : NULL;
    if (a) { WideCharToMultiByte(CP_ACP, 0, w, n, a, k, NULL, NULL); a[k] = a[k + 1] = 0; }
    HeapFree(GetProcessHeap(), 0, w);
    return a;
}
REXAPI BOOL WINAPI rex_FreeEnvironmentStringsA(LPCH p)
{
    typedef LPCH (WINAPI *P)(void);
    P own = (P)host11("KERNEL32.DLL", "GetEnvironmentStrings");
    if (!p || host11("KERNEL32.DLL", "GetEnvironmentStringsA")) return TRUE;
    if (own && own() == p) return TRUE;                 /* (from the old GetEnvironmentStrings: the process's block) */
    HeapFree(GetProcessHeap(), 0, p);
    return TRUE;
}
REXAPI BOOL WINAPI rex_DisableThreadLibraryCalls(HMODULE m) { (void)m; return TRUE; }
REXAPI void WINAPI rex_FreeLibraryAndExitThread(HMODULE m, DWORD c) { FreeLibrary(m); ExitThread(c); }
/* ---- SetHandleInformation / GetHandleInformation: the inherit flag of a handle --------
 *
 * NT 3.51 and later have the two functions.  Programs make an existing handle
 * inheritable with them just before CreateProcess and tell the child the
 * handle's VALUE on its command line (Chromium's process launcher, so every
 * Firefox / Chromium child process: without the flag the child starts without
 * its shared memory and ends in an assertion).  So the flag has to change on
 * the handle itself, under the same value.
 *
 * Windows 9x: KERNEL32 exports only "not implemented" stubs, but the flag
 * exists - bit 31 of the handle's entry in the process handle table.
 * Measured in KERNEL32.DLL of Windows 95 (4.00.950) and 98:
 *     table = [PDB + 44h]                 (PDB: fs:[30h])
 *     entry = table + 4 + index * 8       { DWORD flags; object }
 *     DuplicateHandle stores   flags = access & 7FFFFFFFh | (bInherit ? 80000000h : 0)
 *     index = handle (Windows 95), handle >> 2 (Windows 98)
 * Nothing of this is taken on trust at run time: the first call makes three
 * handles of its own (an event, an inheritable event, a duplicate of the
 * first) and accepts the layout only if their entries say exactly that -
 * same object for the duplicate, another one for the second event, bit 31
 * set on the inheritable one only - for one of the two index rules.
 * Otherwise the functions fail with ERROR_CALL_NOT_IMPLEMENTED.
 *
 * NT 3.1 / 3.5: no such call, and the handle table is the kernel's.  A
 * handle value is reused as soon as it is free (the table's free list), so
 * the handle is replaced by a duplicate with the wanted flag under the same
 * value: duplicate - close - duplicate again, at time-critical priority.
 * Also checked first with a handle of our own (the value must come back and
 * NtQueryObject must report the new flag); if not, the call fails and the
 * caller's handle is not touched.  On a multiprocessor NT 3.x another thread
 * could take the value in between; the result is checked and reported.
 *
 * HANDLE_FLAG_PROTECT_FROM_CLOSE cannot be had on these systems: asking for
 * it fails with ERROR_NOT_SUPPORTED. */
/* The process database is TIB slot 30h.  It is read through the TIB's own
 * address (fs:[18h]), not as "mov r32, fs:[30h]": REXSETUP's PEB fix-up
 * rewrites that instruction in every image it patches on Windows 9x -
 * REXSHIM included - to deliver REXCORE's NT-layout PEB. */
#if defined(__WATCOMC__)
extern DWORD rd18_11(void);
#pragma aux rd18_11 = "mov eax, fs:[0x18]" value [eax];
#elif defined(__GNUC__) && defined(__i386__)
static DWORD rd18_11(void) { DWORD v; __asm__ volatile ("movl %%fs:0x18, %0" : "=r"(v)); return v; }
#else
static DWORD rd18_11(void) { return 0; }
#endif
static DWORD rd30_11(void)
{
    DWORD *tib = (DWORD *)(ULONG_PTR)rd18_11();
    if (!tib || IsBadReadPtr(tib, 0x34)) return 0;
    return tib[0x30 / 4];
}
static int g_hi9 = -1;            /* 9x: -1 not looked at, 0 unusable, 1 index = handle, 2 index = handle / 4 */
static int g_hint = -1;           /* NT 3.x: -1 not looked at, 0 unusable, 1 replace-in-place works */
static DWORD *ht9_entry(HANDLE h, int mode)      /* -> { flags, object } of the handle, NULL if there is none */
{
    BYTE *pdb = (BYTE *)(ULONG_PTR)rd30_11(); DWORD *t, i = (DWORD)(ULONG_PTR)h;
    if (!pdb || IsBadReadPtr(pdb + 0x44, 4)) return NULL;
    t = *(DWORD **)(pdb + 0x44);
    if (!t || IsBadReadPtr(t, 12)) return NULL;
    if (mode == 2) { if (i & 3) return NULL; i >>= 2; }
    if (i >= t[0] || IsBadReadPtr(t + 1 + 2 * i, 8)) return NULL;
    return t + 1 + 2 * i;
}
static int ht9_fits(int mode, HANDLE a, HANDLE b, HANDLE c)
{
    DWORD *ea = ht9_entry(a, mode), *eb = ht9_entry(b, mode), *ec = ht9_entry(c, mode);
    if (!ea || !eb || !ec) return 0;
    return ea[1] && eb[1] && ea[1] == ec[1] && ea[1] != eb[1] &&
           !(ea[0] & 0x80000000UL) && (eb[0] & 0x80000000UL) && !(ec[0] & 0x80000000UL);
}
static void ht9_learn(void)
{
    SECURITY_ATTRIBUTES sa; HANDLE a, b, c = NULL; int m1, m2;
    sa.nLength = sizeof sa; sa.lpSecurityDescriptor = NULL; sa.bInheritHandle = TRUE;
    a = CreateEventA(NULL, TRUE, FALSE, NULL);
    b = CreateEventA(&sa, TRUE, FALSE, NULL);
    if (a && !DuplicateHandle(GetCurrentProcess(), a, GetCurrentProcess(), &c, 0, FALSE, DUPLICATE_SAME_ACCESS)) c = NULL;
    m1 = (a && b && c) ? ht9_fits(1, a, b, c) : 0;
    m2 = (a && b && c) ? ht9_fits(2, a, b, c) : 0;
    g_hi9 = (m1 != m2) ? (m1 ? 1 : 2) : 0;
    if (a) CloseHandle(a);
    if (b) CloseHandle(b);
    if (c) CloseHandle(c);
}
/* Windows 9x: the kernel object behind one of this process's handles (0 when
 * it cannot be told) - two handles to the same process or thread carry the
 * same object.  For GetProcessId (shimapi.c). */
DWORD rexsh_9x_object(HANDLE h)
{
    DWORD *e;
    if (!(GetVersion() & 0x80000000UL)) return 0;
    if (g_hi9 < 0) ht9_learn();
    if (!g_hi9) return 0;
    e = ht9_entry(h, g_hi9);
    return e ? e[1] : 0;
}
static int hnt_query(HANDLE h, DWORD *flags)     /* NT: OBJ_INHERIT of ObjectBasicInformation */
{
    typedef LONG (WINAPI *NQO)(HANDLE, int, PVOID, ULONG, PULONG);
    NQO q = (NQO)host11("NTDLL.DLL", "NtQueryObject");
    DWORD info[14]; ULONG got = 0;
    if (!q || q(h, 0, info, sizeof info, &got) < 0) return 0;
    *flags = (info[0] & 2) ? HANDLE_FLAG_INHERIT : 0;
    return 1;
}
static BOOL hnt_replace(HANDLE h, BOOL inherit)  /* same object, same value, other inherit flag */
{
    HANDLE me = GetCurrentProcess(), th = GetCurrentThread(), d = NULL, n = NULL, extra[32];
    int pri, i, k = 0; BOOL ok;
    if (!DuplicateHandle(me, h, me, &d, 0, inherit, DUPLICATE_SAME_ACCESS)) return FALSE;
    pri = GetThreadPriority(th);
    SetThreadPriority(th, THREAD_PRIORITY_TIME_CRITICAL);
    CloseHandle(h);
    ok = DuplicateHandle(me, d, me, &n, 0, inherit, DUPLICATE_SAME_ACCESS);
    while (ok && n != h && k < 32) { extra[k++] = n; n = NULL; ok = DuplicateHandle(me, d, me, &n, 0, inherit, DUPLICATE_SAME_ACCESS); }
    SetThreadPriority(th, pri);
    for (i = 0; i < k; i++) CloseHandle(extra[i]);
    if (ok && n == h) { CloseHandle(d); return TRUE; }
    if (ok && n) CloseHandle(n);
    CloseHandle(d);
    SetLastError(ERROR_INVALID_HANDLE);           /* the value was taken meanwhile: the handle is gone */
    return FALSE;
}
static void hnt_learn(void)
{
    HANDLE e = CreateEventA(NULL, TRUE, FALSE, NULL); DWORD f0 = 99, f1 = 99;
    g_hint = 0;
    if (!e) return;
    if (hnt_query(e, &f0) && f0 == 0 && hnt_replace(e, TRUE) && hnt_query(e, &f1) && f1 == HANDLE_FLAG_INHERIT) g_hint = 1;
    CloseHandle(e);
}
REXAPI BOOL WINAPI rex_GetHandleInformation(HANDLE h, LPDWORD f)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPDWORD);
    DWORD v = 0;
    if (!f) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (is_nt11()) {
        P real = (P)host11("KERNEL32.DLL", "GetHandleInformation");
        if (real) return real(h, f);
        if (!hnt_query(h, &v)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
        *f = v;
        SetLastError(0);
        return TRUE;
    }
    if (g_hi9 < 0) ht9_learn();
    if (g_hi9 <= 0) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    {
        DWORD *e = ht9_entry(h, g_hi9);
        if (!e || !e[1]) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
        *f = (e[0] & 0x80000000UL) ? HANDLE_FLAG_INHERIT : 0;
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetHandleInformation(HANDLE h, DWORD mask, DWORD flags)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD, DWORD);
    if (is_nt11()) {
        P real = (P)host11("KERNEL32.DLL", "SetHandleInformation");
        DWORD cur = 0;
        if (real) return real(h, mask, flags);
        if (mask & flags & HANDLE_FLAG_PROTECT_FROM_CLOSE) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
        if (!(mask & HANDLE_FLAG_INHERIT)) return TRUE;
        if (g_hint < 0) hnt_learn();
        if (g_hint <= 0) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
        if (!hnt_query(h, &cur)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
        if (cur == (flags & HANDLE_FLAG_INHERIT)) return TRUE;
        return hnt_replace(h, (flags & HANDLE_FLAG_INHERIT) != 0);
    }
    if (mask & flags & HANDLE_FLAG_PROTECT_FROM_CLOSE) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    if (g_hi9 < 0) ht9_learn();
    if (g_hi9 <= 0) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    {
        HANDLE th = GetCurrentThread(); int pri = GetThreadPriority(th); DWORD *e;
        /* the table moves when it grows: no other thread of the process runs between look-up and store */
        SetThreadPriority(th, THREAD_PRIORITY_TIME_CRITICAL);
        e = ht9_entry(h, g_hi9);
        if (e && e[1] && (mask & HANDLE_FLAG_INHERIT)) {
            if (flags & HANDLE_FLAG_INHERIT) e[0] |= 0x80000000UL; else e[0] &= 0x7FFFFFFFUL;
        }
        SetThreadPriority(th, pri);
        if (!e || !e[1]) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetProcessAffinityMask(HANDLE h, PDWORD_PTR p, PDWORD_PTR s)
{ (void)h; if (p) *p = 1; if (s) *s = 1; return TRUE; }
REXAPI DWORD_PTR WINAPI rex_SetThreadAffinityMask(HANDLE h, DWORD_PTR m) { (void)h; (void)m; return 1; }
REXAPI DWORD WINAPI rex_GetProcessHeaps(DWORD n, PHANDLE h) { if (n && h) h[0] = GetProcessHeap(); return 1; }
REXAPI SIZE_T WINAPI rex_HeapCompact(HANDLE h, DWORD f) { (void)h; (void)f; return 0x10000; }
REXAPI BOOL WINAPI rex_HeapLock(HANDLE h) { (void)h; return TRUE; }
REXAPI BOOL WINAPI rex_HeapUnlock(HANDLE h) { (void)h; return TRUE; }
REXAPI BOOL WINAPI rex_HeapValidate(HANDLE h, DWORD f, LPCVOID p) { (void)h; (void)f; (void)p; return TRUE; }
REXAPI BOOL WINAPI rex_HeapWalk(HANDLE h, PVOID e) { (void)h; (void)e; SetLastError(ERROR_NO_MORE_ITEMS); return FALSE; }
REXAPI BOOL WINAPI rex_IsValidLocale(LCID l, DWORD f)
{
    typedef int (WINAPI *P)(LCID, LCTYPE, LPSTR, int);
    P g = (P)host11("KERNEL32.DLL", "GetLocaleInfoA");
    char b[8]; (void)f;
    if (!g) return l == 0x0409 || l == LOCALE_SYSTEM_DEFAULT || l == LOCALE_USER_DEFAULT;
    return g(l, LOCALE_ILANGUAGE, b, sizeof b) > 0;
}
REXAPI BOOL WINAPI rex_AreFileApisANSI(void) { return TRUE; }
REXAPI BOOL WINAPI rex_GetSystemTimeAdjustment(PDWORD a, PDWORD i, PBOOL d)
{ if (a) *a = 100144; if (i) *i = 100144; if (d) *d = TRUE; return TRUE; }

static void two(int v, char *o) { o[0] = (char)('0' + v / 10 % 10); o[1] = (char)('0' + v % 10); }
REXAPI int WINAPI rex_GetDateFormatA(LCID l, DWORD f, const SYSTEMTIME *t, LPCSTR fmt, LPSTR out, int n)
{
    typedef int (WINAPI *P)(LCID, DWORD, const SYSTEMTIME *, LPCSTR, LPSTR, int);
    P g = (P)host11("KERNEL32.DLL", "GetDateFormatA");
    SYSTEMTIME now; char b[16];
    if (g) return g(l, f, t, fmt, out, n);
    if (!t) { GetLocalTime(&now); t = &now; }
    two(t->wMonth, b); b[2] = '/'; two(t->wDay, b + 3); b[5] = '/';
    two(t->wYear / 100, b + 6); two(t->wYear, b + 8); b[10] = 0;
    if (!n) return 11;
    { int q; for (q = 0; q < n - 1 && b[q]; q++) out[q] = b[q]; if (n > 0) out[q] = 0; }
    return n >= 11 ? 11 : 0;
}
REXAPI int WINAPI rex_GetTimeFormatA(LCID l, DWORD f, const SYSTEMTIME *t, LPCSTR fmt, LPSTR out, int n)
{
    typedef int (WINAPI *P)(LCID, DWORD, const SYSTEMTIME *, LPCSTR, LPSTR, int);
    P g = (P)host11("KERNEL32.DLL", "GetTimeFormatA");
    SYSTEMTIME now; char b[16];
    if (g) return g(l, f, t, fmt, out, n);
    if (!t) { GetLocalTime(&now); t = &now; }
    two(t->wHour, b); b[2] = ':'; two(t->wMinute, b + 3); b[5] = ':'; two(t->wSecond, b + 6); b[8] = 0;
    if (!n) return 9;
    { int q; for (q = 0; q < n - 1 && b[q]; q++) out[q] = b[q]; if (n > 0) out[q] = 0; }
    return n >= 9 ? 9 : 0;
}
REXAPI BOOL WINAPI rex_SystemTimeToTzSpecificLocalTime(const TIME_ZONE_INFORMATION *tz, const SYSTEMTIME *u, LPSYSTEMTIME l)
{
    FILETIME a, b;
    if (!u || !l) return FALSE;
    if (tz) {                                     /* the given zone's standard bias */
        ULONGLONG v; SystemTimeToFileTime(u, &a);
        v = ((ULONGLONG)a.dwHighDateTime << 32 | a.dwLowDateTime) - (ULONGLONG)((LONGLONG)tz->Bias * 600000000LL);
        a.dwHighDateTime = (DWORD)(v >> 32); a.dwLowDateTime = (DWORD)v;
        return FileTimeToSystemTime(&a, l);
    }
    return SystemTimeToFileTime(u, &a) && FileTimeToLocalFileTime(&a, &b) && FileTimeToSystemTime(&b, l);
}
DWORD rexsh_pathname11(LPCWSTR s, LPWSTR l, DWORD n, int shortnames);
REXAPI DWORD WINAPI rex_GetShortPathNameW(LPCWSTR l, LPWSTR s, DWORD n)
{
    typedef DWORD (WINAPI *PW)(LPCWSTR, LPWSTR, DWORD);
    PW w = is_nt11() ? (PW)host11("KERNEL32.DLL", "GetShortPathNameW") : NULL;
    if (w) return w(l, s, n);
    return rexsh_pathname11(l, s, n, 1);                /* below, with GetLongPathNameW */
}

/* Windows NT 3.1 has neither form; the ANSI one through the Unicode one */
REXAPI DWORD WINAPI rex_GetShortPathNameA(LPCSTR l, LPSTR s, DWORD n)
{
    typedef DWORD (WINAPI *PA)(LPCSTR, LPSTR, DWORD);
    PA a = (PA)host11("KERNEL32.DLL", "GetShortPathNameA");
    WCHAR wl[MAX_PATH], ws[MAX_PATH]; char out[MAX_PATH]; DWORD r; int k;
    if (a) return a(l, s, n);
    if (!l || !MultiByteToWideChar(CP_ACP, 0, l, -1, wl, MAX_PATH)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    r = rexsh_pathname11(wl, ws, MAX_PATH, 1);
    if (!r || r >= MAX_PATH) return 0;
    k = WideCharToMultiByte(CP_ACP, 0, ws, -1, out, MAX_PATH, NULL, NULL);
    if (k <= 0) return 0;
    if ((DWORD)k > n || !s) return (DWORD)k;            /* the size needed, with the terminator */
    lstrcpyA(s, out);
    return (DWORD)k - 1;
}

/* ---- user-mode I/O completion ports -----------------------------------
 *
 * Windows NT 3.1 and Windows 9x have no I/O completion ports.  A port here is
 * a queue of packets and a semaphore.  Packets come from two sides:
 *
 *   - PostQueuedCompletionStatus, as on a real port;
 *   - overlapped I/O on a file handle associated with the port (NT 3.1 only:
 *     it has overlapped I/O, 9x has none for files and pipes).  ReadFile,
 *     WriteFile and ConnectNamedPipe are bound to REXSHIM there
 *     (shimapi26.c); for an associated handle they give the operation an
 *     event of REXSHIM's own, and a watcher thread turns each finished
 *     operation into a packet - byte count from the OVERLAPPED, the port's
 *     key for the handle, and the error of a failed operation, which
 *     GetQueuedCompletionStatus reports the way a real port does (FALSE with
 *     the OVERLAPPED returned).  An operation that completes at once also
 *     queues its packet, as on a real port.  An OVERLAPPED whose hEvent has
 *     the low bit set is left alone (the documented way to keep an operation
 *     off the port).  CloseHandle (also bound) ends an association and
 *     closes a port.
 *
 * On Windows 9x associating a file handle fails with
 * ERROR_CALL_NOT_IMPLEMENTED; nothing is pretended.  The one kind of handle
 * that can be associated there is a named pipe of REXSHIM's own
 * (shimapi30.c), which does overlapped I/O itself and queues its packets
 * here.
 */
typedef struct rx_pkt { DWORD bytes; ULONG_PTR key; LPOVERLAPPED ov; DWORD err; struct rx_pkt *next; } RX_PKT;
typedef struct { DWORD magic; CRITICAL_SECTION cs; HANDLE sem; RX_PKT *head, *tail; } RX_PORT;
#define RX_PORT_MAGIC 0x54524F50   /* "PORT" */
#define RX_PORT_DEAD  0x44414544   /* closed: the memory stays, late packets are dropped */

typedef struct { HANDLE h; RX_PORT *port; ULONG_PTR key; } RX_ASSOC;
#define RX_ASSOC_MAX 128
#define RX_PORTS_MAX 32
#define RX_PEND_MAX  63
typedef struct { HANDLE ev, appev; LPOVERLAPPED ov; RX_PORT *port; ULONG_PTR key; } RX_PEND;
typedef struct rx_watch { HANDLE thread, wake; RX_PEND p[RX_PEND_MAX]; int n; struct rx_watch *next; } RX_WATCH;

static RX_ASSOC g_assoc[RX_ASSOC_MAX]; static volatile LONG g_nassoc;
static RX_PORT *g_ports[RX_PORTS_MAX]; static volatile LONG g_nports;
static RX_WATCH *g_watch;
static CRITICAL_SECTION g_pcs; static LONG g_pcsi;
static void plock11(void) { rexl_cs_once(&g_pcsi, &g_pcs); EnterCriticalSection(&g_pcs); }
#define punlock11() LeaveCriticalSection(&g_pcs)

static int port_live11(HANDLE port)
{
    int i;
    if (!port || !g_nports) return 0;
    for (i = 0; i < RX_PORTS_MAX; i++) if (g_ports[i] == (RX_PORT *)port) return ((RX_PORT *)port)->magic == RX_PORT_MAGIC;
    return 0;
}

static BOOL post11(RX_PORT *p, DWORD bytes, ULONG_PTR key, LPOVERLAPPED ov, DWORD err)
{
    RX_PKT *k;
    if (!p || p->magic != RX_PORT_MAGIC) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    k = (RX_PKT *)HeapAlloc(GetProcessHeap(), 0, sizeof *k);
    if (!k) return FALSE;
    k->bytes = bytes; k->key = key; k->ov = ov; k->err = err; k->next = NULL;
    EnterCriticalSection(&p->cs);
    if (p->tail) p->tail->next = k; else p->head = k;
    p->tail = k;
    LeaveCriticalSection(&p->cs);
    ReleaseSemaphore(p->sem, 1, NULL);
    return TRUE;
}

REXAPI ULONG WINAPI rex_RtlNtStatusToDosError(LONG s);

static DWORD WINAPI watch11(LPVOID arg)
{
    RX_WATCH *w = (RX_WATCH *)arg;
    for (;;) {
        HANDLE hs[RX_PEND_MAX + 1]; int n, i; DWORD r; RX_PEND d;
        plock11();
        hs[0] = w->wake;
        n = w->n;
        for (i = 0; i < n; i++) hs[1 + i] = w->p[i].ev;
        punlock11();
        r = WaitForMultipleObjects((DWORD)n + 1, hs, FALSE, INFINITE);
        if (r == WAIT_OBJECT_0 || r >= WAIT_OBJECT_0 + (DWORD)n + 1) {
            if (r == WAIT_FAILED) Sleep(10);
            continue;
        }
        plock11();
        for (i = 0; i < w->n && w->p[i].ev != hs[r - WAIT_OBJECT_0]; i++) ;
        if (i == w->n) { punlock11(); continue; }
        d = w->p[i];
        w->p[i] = w->p[--w->n];
        punlock11();
        {   /* the OVERLAPPED is only read here: the program may reuse it as
             * soon as it learns of the completion (GetOverlappedResult) */
            LONG st = (LONG)d.ov->Internal; DWORD bytes = (DWORD)d.ov->InternalHigh;
            CloseHandle(d.ev);
            if (d.appev) SetEvent(d.appev);             /* the program's own event, as the system signals it */
            post11(d.port, bytes, d.key, d.ov, st ? rex_RtlNtStatusToDosError(st) : 0);
        }
    }
}

static int pend11(const RX_PEND *d)
{
    RX_WATCH *w; DWORD tid; int ok = 0;
    plock11();
    for (w = g_watch; w && w->n >= RX_PEND_MAX; w = w->next) ;
    if (!w) {
        w = (RX_WATCH *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *w);
        if (w) {
            w->wake = CreateEventA(NULL, FALSE, FALSE, NULL);
            w->thread = w->wake ? CreateThread(NULL, 0, watch11, w, 0, &tid) : NULL;
            if (!w->thread) { if (w->wake) CloseHandle(w->wake); HeapFree(GetProcessHeap(), 0, w); w = NULL; }
            else { w->next = g_watch; g_watch = w; }
        }
    }
    if (w) { w->p[w->n++] = *d; SetEvent(w->wake); ok = 1; }
    punlock11();
    return ok;
}

/* for the I/O wrappers (shimapi26.c).  pre: is h associated?  Then *ev is an
 * event put into ov->hEvent for the call, *st what post needs.  post: the
 * call returned r with last error e. */
typedef struct { RX_PORT *port; ULONG_PTR key; HANDLE ev, appev; } RX_IOST;
int rexsh_port_pre(HANDLE h, LPOVERLAPPED ov, void *state)
{
    RX_IOST *s = (RX_IOST *)state; int i, hit = 0;
    if (!g_nassoc || !ov || ((ULONG_PTR)ov->hEvent & 1)) return 0;
    plock11();
    for (i = 0; i < RX_ASSOC_MAX; i++)
        if (g_assoc[i].h == h && g_assoc[i].port) { s->port = g_assoc[i].port; s->key = g_assoc[i].key; hit = 1; break; }
    punlock11();
    if (!hit) return 0;
    s->ev = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (!s->ev) return 0;
    s->appev = ov->hEvent;
    ov->hEvent = s->ev;
    return 1;
}
BOOL rexsh_port_post(void *state, LPOVERLAPPED ov, BOOL r, DWORD e, DWORD bytes)
{
    RX_IOST *s = (RX_IOST *)state;
    if (r) {                                         /* done at once: the packet is queued all the same */
        ov->hEvent = s->appev; CloseHandle(s->ev);
        post11(s->port, bytes, s->key, ov, 0);
        return TRUE;
    }
    if (e == ERROR_IO_PENDING) {
        RX_PEND d;
        /* the system took the event when the operation started: the
         * program's own goes back now, in the program's thread, and the
         * watcher never writes to the OVERLAPPED */
        ov->hEvent = s->appev;
        if (s->appev) ResetEvent(s->appev);             /* not signalled before the operation ends */
        d.ev = s->ev; d.appev = s->appev; d.ov = ov; d.port = s->port; d.key = s->key;
        if (pend11(&d)) { SetLastError(ERROR_IO_PENDING); return FALSE; }
        /* no watcher: wait here, then report as a completed call */
        WaitForSingleObject(s->ev, INFINITE);
        CloseHandle(s->ev);
        if (s->appev) SetEvent(s->appev);
        post11(s->port, (DWORD)ov->InternalHigh, s->key, ov, ov->Internal ? rex_RtlNtStatusToDosError((LONG)ov->Internal) : 0);
        SetLastError(ERROR_IO_PENDING);
        return FALSE;
    }
    ov->hEvent = s->appev; CloseHandle(s->ev);       /* failed outright: no packet, as on a real port */
    SetLastError(e);
    return FALSE;
}
/* CloseHandle on these hosts: 1 = it was a port (closed), 0 = go on with the real call */
int rexsh_port_close(HANDLE h)
{
    int i, was = 0;
    if (!g_nassoc && !g_nports) return 0;
    plock11();
    for (i = 0; i < RX_ASSOC_MAX; i++)
        if (g_assoc[i].port && g_assoc[i].h == h) { g_assoc[i].port = NULL; g_assoc[i].h = NULL; InterlockedDecrement((LONG *)&g_nassoc); }
    for (i = 0; i < RX_PORTS_MAX; i++)
        if (g_ports[i] && g_ports[i] == (RX_PORT *)h) {
            int k;
            g_ports[i]->magic = RX_PORT_DEAD; g_ports[i] = NULL; InterlockedDecrement((LONG *)&g_nports); was = 1;
            for (k = 0; k < RX_ASSOC_MAX; k++)
                if (g_assoc[k].port == (RX_PORT *)h) { g_assoc[k].port = NULL; g_assoc[k].h = NULL; InterlockedDecrement((LONG *)&g_nassoc); }
        }
    punlock11();
    return was;
}

/* for the named pipes of Windows 9x (shimapi30.c), which complete their
 * operations themselves: the port a handle is associated with, and a packet
 * for it */
int rexsh_port_find(HANDLE h, void **port, ULONG_PTR *key)
{
    int i, hit = 0;
    if (!g_nassoc) return 0;
    plock11();
    for (i = 0; i < RX_ASSOC_MAX; i++)
        if (g_assoc[i].h == h && g_assoc[i].port) { *port = g_assoc[i].port; *key = g_assoc[i].key; hit = 1; break; }
    punlock11();
    return hit;
}
void rexsh_port_queue(void *port, DWORD bytes, ULONG_PTR key, LPOVERLAPPED ov, DWORD err)
{ post11((RX_PORT *)port, bytes, key, ov, err); }
int rexsh_p9_is(HANDLE h);
int rexsh_p9_known(HANDLE h);
int rexsh_p9_cancel(HANDLE h, LPOVERLAPPED ov, int anythread);

REXAPI HANDLE WINAPI rex_CreateIoCompletionPort(HANDLE file, HANDLE port, ULONG_PTR key, DWORD conc)
{
    RX_PORT *p; int i;
    (void)conc;
    if (port && !port_live11(port)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (file != INVALID_HANDLE_VALUE && !port) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (port && file == INVALID_HANDLE_VALUE) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (port) {                                      /* associate a file handle */
        /* Windows 9x has no overlapped file I/O; REXSHIM's named pipes do it themselves */
        if (!is_nt11() && !rexsh_p9_is(file)) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
        plock11();
        for (i = 0; i < RX_ASSOC_MAX; i++)
            if (g_assoc[i].port && g_assoc[i].h == file) { punlock11(); SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
        for (i = 0; i < RX_ASSOC_MAX && g_assoc[i].port; i++) ;
        if (i == RX_ASSOC_MAX) { punlock11(); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
        g_assoc[i].h = file; g_assoc[i].port = (RX_PORT *)port; g_assoc[i].key = key;
        InterlockedIncrement((LONG *)&g_nassoc);
        punlock11();
        return port;
    }
    p = (RX_PORT *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *p);
    if (!p) return NULL;
    p->magic = RX_PORT_MAGIC;
    InitializeCriticalSection(&p->cs);
    p->sem = CreateSemaphoreA(NULL, 0, 0x7FFFFFFF, NULL);
    plock11();
    for (i = 0; i < RX_PORTS_MAX && g_ports[i]; i++) ;
    if (i < RX_PORTS_MAX) { g_ports[i] = p; InterlockedIncrement((LONG *)&g_nports); }
    punlock11();
    if (i == RX_PORTS_MAX) { CloseHandle(p->sem); DeleteCriticalSection(&p->cs); HeapFree(GetProcessHeap(), 0, p); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    return (HANDLE)p;
}

REXAPI BOOL WINAPI rex_PostQueuedCompletionStatus(HANDLE port, DWORD bytes, ULONG_PTR key, LPOVERLAPPED ov)
{
    if (!port_live11(port)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    return post11((RX_PORT *)port, bytes, key, ov, 0);
}

REXAPI BOOL WINAPI rex_GetQueuedCompletionStatus(HANDLE port, LPDWORD bytes, PULONG_PTR key, LPOVERLAPPED *ov, DWORD ms)
{
    RX_PORT *p = (RX_PORT *)port; RX_PKT *k; DWORD err;
    if (ov) *ov = NULL;
    if (!port_live11(port)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    if (WaitForSingleObject(p->sem, ms) != WAIT_OBJECT_0) { SetLastError(WAIT_TIMEOUT); return FALSE; }
    EnterCriticalSection(&p->cs);
    k = p->head;
    if (k) { p->head = k->next; if (!p->head) p->tail = NULL; }
    LeaveCriticalSection(&p->cs);
    if (!k) { SetLastError(WAIT_TIMEOUT); return FALSE; }
    if (bytes) *bytes = k->bytes;
    if (key) *key = k->key;
    if (ov) *ov = k->ov;
    err = k->err;
    HeapFree(GetProcessHeap(), 0, k);
    if (err) { SetLastError(err); return FALSE; }    /* a failed operation: FALSE with its OVERLAPPED */
    return TRUE;
}

/* ======================================================================== */
/*  kernel32 - NT 3.5x / 95                                                  */
/* ======================================================================== */
int rexsh_rdc_cancel(HANDLE h);                         /* shimapi42.c */
REXAPI BOOL WINAPI rex_CancelIo(HANDLE h)
{
    typedef BOOL (WINAPI *P)(HANDLE);
    P real;
    if (rexsh_rdc_cancel(h)) return TRUE;            /* a directory watch of REXSHIM's */
    if (!is_nt11()) {                                /* a named pipe of ours: its pending operations end as aborted */
        if (rexsh_p9_cancel(h, NULL, 0) || rexsh_p9_known(h)) return TRUE;
        real = (P)host11("KERNEL32.DLL", "CancelIo");                /* Windows 98 / ME */
        if (real) return real(h);
    }
    return TRUE;                                     /* nothing pending we could cancel */
}

REXAPI BOOL WINAPI rex_CopyFileExW(LPCWSTR s, LPCWSTR d, PVOID prog, LPVOID data, LPBOOL cancel, DWORD f)
{
    char a[MAX_PATH * 2], b[MAX_PATH * 2];
    (void)prog; (void)data; (void)cancel;
    if (is_nt11()) return CopyFileW(s, d, (f & 1) != 0);
    return CopyFileA(pa11(s, a, sizeof a), pa11(d, b, sizeof b), (f & 1) != 0);
}

/* GetDiskFreeSpaceEx takes any directory of the volume; the GetDiskFreeSpace
 * it is built on here (NT 3.x, Windows 95 RTM) only the root ("E:\", or
 * "\\server\share\"), and answers ERROR_INVALID_NAME for anything else.
 * root11() cuts a path down to that root; NULL = current drive stays NULL. */
static const char *root11(const char *path, char *out, int cap)
{
    int i, n = 0;
    if (!path || !path[0]) return NULL;
    if (path[0] == '\\' && path[1] == '\\' && path[2] == '?' && path[3] == '\\') {   /* device syntax */
        path += 4;
        if ((path[0] == 'U' || path[0] == 'u') && (path[1] == 'N' || path[1] == 'n') &&
            (path[2] == 'C' || path[2] == 'c') && path[3] == '\\') {
            const char *q = path + 4; n = 0;                 /* \\?\UNC\server\share -> \\server\share\ */
            out[0] = '\\'; out[1] = '\\';
            for (i = 0; q[i] && i < cap - 4; i++) { if (q[i] == '\\' && ++n == 2) break; out[2 + i] = q[i]; }
            out[2 + i] = '\\'; out[3 + i] = 0;
            return out;
        }
    }
    if (path[1] == ':') { out[0] = path[0]; out[1] = ':'; out[2] = '\\'; out[3] = 0; return out; }
    if ((path[0] == '\\' || path[0] == '/') && (path[1] == '\\' || path[1] == '/')) {
        for (i = 2; path[i] && i < cap - 2; i++) {       /* \\server\share */
            if (path[i] == '\\' || path[i] == '/') { if (++n == 2) break; }
        }
        memcpy(out, path, i); out[i] = '\\'; out[i + 1] = 0;
        return out;
    }
    return NULL;                                        /* relative: the current drive */
}
REXAPI BOOL WINAPI rex_GetDiskFreeSpaceExA(LPCSTR dir, PULARGE_INTEGER avail, PULARGE_INTEGER total, PULARGE_INTEGER fr)
{
    typedef BOOL (WINAPI *P)(LPCSTR, PULARGE_INTEGER, PULARGE_INTEGER, PULARGE_INTEGER);
    static P ex; static int asked;
    DWORD spc, bps, nfree, ntot; char r[MAX_PATH]; ULONGLONG cl;
    if (!asked) { asked = 1; ex = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetDiskFreeSpaceExA"); }
    if (ex) return ex(dir, avail, total, fr);           /* 95 OSR2, NT 4.0 and later */
    if (!GetDiskFreeSpaceA(root11(dir, r, sizeof r), &spc, &bps, &nfree, &ntot)) return FALSE;
    cl = (ULONGLONG)spc * bps;
    if (avail) avail->QuadPart = cl * nfree;
    if (total) total->QuadPart = cl * ntot;
    if (fr) fr->QuadPart = cl * nfree;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetDiskFreeSpaceExW(LPCWSTR dir, PULARGE_INTEGER avail, PULARGE_INTEGER total, PULARGE_INTEGER fr)
{
    char a[MAX_PATH * 2];
    return rex_GetDiskFreeSpaceExA(dir ? pa11(dir, a, sizeof a) : NULL, avail, total, fr);
}

/* shell32's name for the same query */
REXAPI BOOL WINAPI rex_SHGetDiskFreeSpaceExA(LPCSTR dir, PULARGE_INTEGER avail, PULARGE_INTEGER total, PULARGE_INTEGER fr)
{ return rex_GetDiskFreeSpaceExA(dir, avail, total, fr); }
REXAPI BOOL WINAPI rex_SHGetDiskFreeSpaceExW(LPCWSTR dir, PULARGE_INTEGER avail, PULARGE_INTEGER total, PULARGE_INTEGER fr)
{ return rex_GetDiskFreeSpaceExW(dir, avail, total, fr); }

REXAPI BOOL WINAPI rex_GetFileAttributesExA(LPCSTR f, int lvl, LPVOID info)
{
    WIN32_FIND_DATAA fd; HANDLE h; WIN32_FILE_ATTRIBUTE_DATA *d = (WIN32_FILE_ATTRIBUTE_DATA *)info;
    DWORD at;
    if (lvl != 0 || !f || !info) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    at = GetFileAttributesA(f);
    if (at == 0xFFFFFFFF) return FALSE;
    memset(d, 0, sizeof *d);
    d->dwFileAttributes = at;
    h = FindFirstFileA(f, &fd);               /* roots ("C:\") have no find data */
    if (h != INVALID_HANDLE_VALUE) {
        FindClose(h);
        d->ftCreationTime = fd.ftCreationTime; d->ftLastAccessTime = fd.ftLastAccessTime;
        d->ftLastWriteTime = fd.ftLastWriteTime;
        d->nFileSizeHigh = fd.nFileSizeHigh; d->nFileSizeLow = fd.nFileSizeLow;
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetFileAttributesExW(LPCWSTR f, int lvl, LPVOID info)
{
    WIN32_FIND_DATAW fd; HANDLE h; WIN32_FILE_ATTRIBUTE_DATA *d = (WIN32_FILE_ATTRIBUTE_DATA *)info;
    DWORD at; char a[MAX_PATH * 2];
    if (!is_nt11()) return rex_GetFileAttributesExA(pa11(f, a, sizeof a), lvl, info);
    if (lvl != 0 || !f || !info) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    at = GetFileAttributesW(f);
    if (at == 0xFFFFFFFF) return FALSE;
    memset(d, 0, sizeof *d);
    d->dwFileAttributes = at;
    h = FindFirstFileW(f, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        FindClose(h);
        d->ftCreationTime = fd.ftCreationTime; d->ftLastAccessTime = fd.ftLastAccessTime;
        d->ftLastWriteTime = fd.ftLastWriteTime;
        d->nFileSizeHigh = fd.nFileSizeHigh; d->nFileSizeLow = fd.nFileSizeLow;
    }
    return TRUE;
}

REXAPI HANDLE WINAPI rex_FindFirstFileExW(LPCWSTR p, int lvl, LPVOID fd, int op, LPVOID filt, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(LPCWSTR, LPWIN32_FIND_DATAW);
    P u;
    (void)lvl; (void)op; (void)filt; (void)fl;
    if (is_nt11()) return FindFirstFileW(p, (LPWIN32_FIND_DATAW)fd);
    u = (P)p11("REXUNI.DLL", "FindFirstFileW");
    if (!u) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return INVALID_HANDLE_VALUE; }
    return u(p, (LPWIN32_FIND_DATAW)fd);
}

/* GetLongPathNameW / GetShortPathNameW where the system has neither (or
 * only an ANSI GetShortPathName): every component after the root is looked
 * up with FindFirstFile and replaced by its long name, or by its 8.3 name
 * (cAlternateFileName; the long name where it is already 8.3).  The root is
 * kept as written: "X:", "\\server\share", "\\?\X:", "\\?\UNC\server\share"
 * (the "\\?\" forms are looked up without the prefix, which NT 3.x and 9x do
 * not know).  "." and ".." stay.  A component that does not exist:
 * ERROR_FILE_NOT_FOUND, as the system answers.  Size rules as documented:
 * too small a buffer - the size needed with the NUL; else the length. */
static DWORD pathname11(LPCWSTR s, LPWSTR l, DWORD n, int shortnames)
{
    WCHAR out[MAX_PATH * 2], pb[MAX_PATH * 2]; int i = 0, o = 0, p = 0, len, k;
    if (!s) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    len = wl11(s);
    if (len >= MAX_PATH * 2 - 1) { SetLastError(ERROR_FILENAME_EXCED_RANGE); return 0; }
    /* the root */
    if (len >= 8 && s[0] == '\\' && s[1] == '\\' && s[2] == '?' && s[3] == '\\' &&
        (s[4] | 32) == 'u' && (s[5] | 32) == 'n' && (s[6] | 32) == 'c' && s[7] == '\\') {
        int sl = 0;
        for (k = 0; k < 8; k++) out[o++] = s[k];
        pb[p++] = '\\'; pb[p++] = '\\';
        for (i = 8; i < len && !(s[i] == '\\' && ++sl == 2); i++) { out[o++] = s[i]; pb[p++] = s[i]; }
    } else if (len >= 4 && s[0] == '\\' && s[1] == '\\' && s[2] == '?' && s[3] == '\\') {
        for (k = 0; k < 4; k++) out[o++] = s[k];
        i = 4;
        if (len >= 6 && s[5] == ':') { out[o++] = s[4]; out[o++] = ':'; pb[p++] = s[4]; pb[p++] = ':'; i = 6; }
    } else if (len >= 2 && s[0] == '\\' && s[1] == '\\') {
        int sl = 0;
        for (i = 0; i < len && !(i > 2 && s[i] == '\\' && ++sl == 2); i++) { out[o++] = s[i]; pb[p++] = s[i]; }
    } else if (len >= 2 && s[1] == ':') {
        out[o++] = s[0]; out[o++] = ':'; pb[p++] = s[0]; pb[p++] = ':'; i = 2;
    }
    while (i < len) {
        if (s[i] == '\\' || s[i] == '/') { out[o++] = '\\'; pb[p++] = '\\'; i++; continue; }
        {
            int st = i; WCHAR comp[MAX_PATH]; WIN32_FIND_DATAA fd; HANDLE h; char q[MAX_PATH * 2];
            while (i < len && s[i] != '\\' && s[i] != '/') i++;
            for (k = 0; k < i - st && k < MAX_PATH - 1; k++) comp[k] = s[st + k];
            comp[k] = 0;
            if (!(k == 1 && comp[0] == '.') && !(k == 2 && comp[0] == '.' && comp[1] == '.')) {
                WCHAR probe[MAX_PATH * 2];
                if (p + k >= MAX_PATH * 2) { SetLastError(ERROR_FILENAME_EXCED_RANGE); return 0; }
                memcpy(probe, pb, p * sizeof(WCHAR));
                memcpy(probe + p, comp, (k + 1) * sizeof(WCHAR));
                h = FindFirstFileA(pa11(probe, q, sizeof q), &fd);
                if (h == INVALID_HANDLE_VALUE) { SetLastError(ERROR_FILE_NOT_FOUND); return 0; }
                FindClose(h);
                aw11(shortnames && fd.cAlternateFileName[0] ? fd.cAlternateFileName : fd.cFileName, comp, MAX_PATH);
                k = wl11(comp);
            }
            if (o + k >= MAX_PATH * 2 || p + k >= MAX_PATH * 2) { SetLastError(ERROR_FILENAME_EXCED_RANGE); return 0; }
            memcpy(out + o, comp, k * sizeof(WCHAR)); o += k;
            memcpy(pb + p, comp, k * sizeof(WCHAR)); p += k;
        }
    }
    out[o] = 0;
    if (!l || n < (DWORD)o + 1) return (DWORD)o + 1;
    memcpy(l, out, (o + 1) * sizeof(WCHAR));
    return (DWORD)o;
}
REXAPI DWORD WINAPI rex_GetLongPathNameW(LPCWSTR s, LPWSTR l, DWORD n) { return pathname11(s, l, n, 0); }
DWORD rexsh_pathname11(LPCWSTR s, LPWSTR l, DWORD n, int shortnames) { return pathname11(s, l, n, shortnames); }

REXAPI DWORD WINAPI rex_SignalObjectAndWait(HANDLE sig, HANDLE w, DWORD ms, BOOL alertable)
{
    (void)alertable;
    if (!SetEvent(sig) && !ReleaseMutex(sig) && !ReleaseSemaphore(sig, 1, NULL)) return WAIT_FAILED;
    return WaitForSingleObject(w, ms);
}

REXAPI LPVOID WINAPI rex_VirtualAllocEx(HANDLE p, LPVOID a, SIZE_T n, DWORD t, DWORD pr)
{
    if (p == GetCurrentProcess() || p == (HANDLE)(LONG_PTR)-1) return VirtualAlloc(a, n, t, pr);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return NULL;
}
REXAPI BOOL WINAPI rex_VirtualFreeEx(HANDLE p, LPVOID a, SIZE_T n, DWORD t)
{
    if (p == GetCurrentProcess() || p == (HANDLE)(LONG_PTR)-1) return VirtualFree(a, n, t);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
}
REXAPI DWORD WINAPI rex_SetCriticalSectionSpinCount(LPCRITICAL_SECTION c, DWORD n) { (void)c; (void)n; return 0; }
REXAPI DWORD WINAPI rex_SetThreadIdealProcessor(HANDLE t, DWORD p) { (void)t; (void)p; return 0; }
REXAPI DWORD WINAPI rex_SetThreadExecutionState(DWORD f) { (void)f; return 0x80000000UL; }
REXAPI BOOL WINAPI rex_GetSystemPowerStatus(LPSYSTEM_POWER_STATUS s)
{
    if (!s) return FALSE;
    memset(s, 0, sizeof *s);
    s->ACLineStatus = 1; s->BatteryFlag = 128; s->BatteryLifePercent = 255;
    s->BatteryLifeTime = s->BatteryFullLifeTime = 0xFFFFFFFF;
    return TRUE;
}
/* CreateToolhelp32Snapshot, Process32FirstW / NextW: shimapi29.c */

/* ---- ntdll ---------------------------------------------------------------- */
REXAPI ULONG WINAPI rex_RtlNtStatusToDosError(LONG s)
{
    static const struct { LONG st; ULONG e; } m[] = {
        { 0, 0 }, { (LONG)0xC0000005L, ERROR_NOACCESS }, { (LONG)0xC0000008L, ERROR_INVALID_HANDLE },
        { (LONG)0xC000000DL, ERROR_INVALID_PARAMETER }, { (LONG)0xC0000017L, ERROR_NOT_ENOUGH_MEMORY },
        { (LONG)0xC0000022L, ERROR_ACCESS_DENIED }, { (LONG)0xC0000023L, ERROR_INSUFFICIENT_BUFFER },
        { (LONG)0xC0000034L, ERROR_FILE_NOT_FOUND }, { (LONG)0xC000003AL, ERROR_PATH_NOT_FOUND },
        { (LONG)0xC0000035L, ERROR_ALREADY_EXISTS }, { (LONG)0xC0000002L, ERROR_INVALID_FUNCTION },
        { (LONG)0xC00000BBL, ERROR_NOT_SUPPORTED }, { (LONG)0x00000102L, WAIT_TIMEOUT },
        { (LONG)0x80000005L, ERROR_MORE_DATA }, { (LONG)0xC0000004L, ERROR_BAD_LENGTH } };
    typedef ULONG (WINAPI *P)(LONG);
    P h = (P)host11("NTDLL.DLL", "RtlNtStatusToDosError");
    int i;
    if (h) return h(s);
    for (i = 0; i < (int)(sizeof m / sizeof m[0]); i++) if (m[i].st == s) return m[i].e;
    return ERROR_MR_MID_NOT_FOUND;
}

/* ======================================================================== */
/*  shlwapi                                                                 */
/* ======================================================================== */
REXAPI LPWSTR WINAPI rex_PathFindFileNameW(LPCWSTR p)
{
    LPCWSTR r = p;
    if (!p) return NULL;
    for (; *p; p++) if ((*p == '\\' || *p == '/' || *p == ':') && p[1]) r = p + 1;
    return (LPWSTR)r;
}
REXAPI BOOL WINAPI rex_PathRemoveFileSpecW(LPWSTR p)
{
    LPWSTR s, last = NULL;
    if (!p || !*p) return FALSE;
    for (s = p; *s; s++) if (*s == '\\' || *s == '/') last = s;
    if (!last) { if (p[0] && p[1] == ':') { if (p[2]) { p[2] = 0; return TRUE; } return FALSE; } p[0] = 0; return TRUE; }
    if (last == p) { if (p[1]) { p[1] = 0; return TRUE; } return FALSE; }            /* "\x" -> "\" */
    if (last == p + 2 && p[1] == ':') { if (p[3]) { p[3] = 0; return TRUE; } return FALSE; }   /* "C:\x" */
    *last = 0;
    return TRUE;
}
REXAPI void WINAPI rex_PathStripPathW(LPWSTR p)
{
    LPWSTR f = rex_PathFindFileNameW(p);
    if (f && f != p) memmove(p, f, (wl11(f) + 1) * sizeof(WCHAR));
}
REXAPI BOOL WINAPI rex_PathStripToRootW(LPWSTR p)
{
    int i, sl = 0;
    if (!p) return FALSE;
    if (p[0] && p[1] == ':') { p[2] = p[2] == '\\' ? '\\' : 0; if (p[2]) p[3] = 0; return TRUE; }
    if (p[0] == '\\' && p[1] == '\\') {
        for (i = 2; p[i]; i++) if (p[i] == '\\' && ++sl == 2) { p[i] = 0; return TRUE; }
        return TRUE;
    }
    if (p[0] == '\\') { p[1] = 0; return TRUE; }
    p[0] = 0;
    return FALSE;
}
REXAPI BOOL WINAPI rex_PathAppendW(LPWSTR p, LPCWSTR more)
{
    int L;
    if (!p || !more) return FALSE;
    while (*more == '\\') more++;
    L = wl11(p);
    if (L && p[L - 1] != '\\' && *more) p[L++] = '\\';
    if (L + wl11(more) >= MAX_PATH) return FALSE;
    wcp11(p + L, more, MAX_PATH - L);
    return TRUE;
}
REXAPI BOOL WINAPI rex_PathCanonicalizeW(LPWSTR out, LPCWSTR in)
{
    WCHAR b[MAX_PATH]; int o = 0, i = 0, root = 0;
    if (!out || !in) return FALSE;
    if (in[0] && in[1] == ':') { b[o++] = in[0]; b[o++] = ':'; i = 2; }
    if (in[i] == '\\') { b[o++] = '\\'; i++; }
    else if (in[0] == '\\' && in[1] == '\\') { b[o++] = '\\'; b[o++] = '\\'; i = 2; }
    root = o;
    while (in[i]) {
        int st = i, k;
        while (in[i] && in[i] != '\\') i++;
        k = i - st;
        if (k == 1 && in[st] == '.') { }
        else if (k == 2 && in[st] == '.' && in[st + 1] == '.') {
            if (o > root) { o--; while (o > root && b[o - 1] != '\\') o--; }
        } else {
            if (o + k + 1 >= MAX_PATH) return FALSE;
            memcpy(b + o, in + st, k * sizeof(WCHAR)); o += k;
            if (in[i] == '\\') b[o++] = '\\';
        }
        if (in[i] == '\\') i++;
    }
    if (o > root && b[o - 1] == '\\' && in[wl11(in) - 1] != '\\') o--;
    if (!o) b[o++] = '\\';
    b[o] = 0;
    wcp11(out, b, MAX_PATH);
    return TRUE;
}
REXAPI LPWSTR WINAPI rex_PathCombineW(LPWSTR d, LPCWSTR dir, LPCWSTR f)
{
    WCHAR t[MAX_PATH];
    if (!d) return NULL;
    if (!dir && !f) { d[0] = 0; return NULL; }
    if (f && (f[0] == '\\' || (f[0] && f[1] == ':')) ) wcp11(t, f, MAX_PATH);
    else {
        wcp11(t, dir ? dir : L"", MAX_PATH);
        if (f && !rex_PathAppendW(t, f)) { d[0] = 0; return NULL; }
    }
    return rex_PathCanonicalizeW(d, t) ? d : NULL;
}
REXAPI int WINAPI rex_PathCommonPrefixW(LPCWSTR a, LPCWSTR b, LPWSTR out)
{
    int i = 0, last = 0;
    if (!a || !b) return 0;
    while (a[i] && b[i] && up11ci(a[i]) == up11ci(b[i])) { if (a[i] == '\\') last = i; i++; }
    if (!a[i] && !b[i]) last = i;
    else if ((!a[i] && b[i] == '\\') || (!b[i] && a[i] == '\\')) last = i;
    if (out) { memcpy(out, a, last * sizeof(WCHAR)); out[last] = 0; }
    return last;
}
/* ---- more of shlwapi's path helpers (Mypal 78) ------------------------------ */
REXAPI LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);
REXAPI int WINAPI rex_PathGetDriveNumberW(LPCWSTR p)
{
    WCHAR c;
    if (!p) return -1;
    if (p[0] == '\\' && p[1] == '\\' && p[2] == '?' && p[3] == '\\') p += 4;      /* device syntax */
    c = p[0];
    if (c >= 'a' && c <= 'z') c = (WCHAR)(c - 32);
    return (c >= 'A' && c <= 'Z' && p[1] == ':') ? c - 'A' : -1;
}
REXAPI int WINAPI rex_PathGetDriveNumberA(LPCSTR p)
{
    WCHAR w[8]; int i;
    if (!p) return -1;
    for (i = 0; i < 7 && p[i]; i++) w[i] = (unsigned char)p[i];
    w[i] = 0;
    return rex_PathGetDriveNumberW(w);
}
/* relative = neither "\..." nor "X:..." (as shlwapi: "C:foo" counts as not relative) */
REXAPI BOOL WINAPI rex_PathIsRelativeW(LPCWSTR p)
{ return !p || !p[0] || !(p[0] == '\\' || (p[0] && p[1] == ':')); }
REXAPI BOOL WINAPI rex_PathIsRelativeA(LPCSTR p)
{ return !p || !p[0] || !(p[0] == '\\' || (p[0] && p[1] == ':')); }
/* the full path of a name, searched on the PATH when it has no directory */
REXAPI BOOL WINAPI rex_PathSearchAndQualifyW(LPCWSTR p, LPWSTR out, UINT cch)
{
    char a[MAX_PATH * 2], full[MAX_PATH * 2], *fp; DWORD n;
    if (!p || !out || !cch) return FALSE;
    pa11(p, a, sizeof a);
    n = 0;
    if (!strchr(a, '\\') && !strchr(a, '/') && !strchr(a, ':')) n = SearchPathA(NULL, a, NULL, sizeof full, full, &fp);
    if (!n || n >= sizeof full) n = GetFullPathNameA(a, sizeof full, full, &fp);
    if (!n || n >= sizeof full) return FALSE;
    return MultiByteToWideChar(CP_ACP, 0, full, -1, out, (int)cch) != 0;
}
REXAPI HRESULT WINAPI rex_SHStrDupW(LPCWSTR src, LPWSTR *out)
{
    int n;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!src) return E_INVALIDARG;
    n = lstrlenW(src) + 1;
    *out = (LPWSTR)rex_CoTaskMemAlloc(n * sizeof(WCHAR));
    if (!*out) return E_OUTOFMEMORY;
    memcpy(*out, src, n * sizeof(WCHAR));
    return S_OK;
}
REXAPI HRESULT WINAPI rex_SHStrDupA(LPCSTR src, LPWSTR *out)
{
    int n;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (!src) return E_INVALIDARG;
    n = MultiByteToWideChar(CP_ACP, 0, src, -1, NULL, 0);
    *out = (LPWSTR)rex_CoTaskMemAlloc((n + 1) * sizeof(WCHAR));
    if (!*out) return E_OUTOFMEMORY;
    MultiByteToWideChar(CP_ACP, 0, src, -1, *out, n + 1);
    return S_OK;
}

REXAPI BOOL WINAPI rex_PathIsUNCServerShareW(LPCWSTR p)
{
    int sl = 0;
    if (!p || p[0] != '\\' || p[1] != '\\') return FALSE;
    for (p += 2; *p; p++) if (*p == '\\') sl++;
    return sl == 1;
}
REXAPI BOOL WINAPI rex_PathQuoteSpacesW(LPWSTR p)
{
    int L, i, sp = 0;
    if (!p) return FALSE;
    L = wl11(p);
    for (i = 0; i < L; i++) if (p[i] == ' ') sp = 1;
    if (!sp || L + 3 > MAX_PATH) return FALSE;
    memmove(p + 1, p, (L + 1) * sizeof(WCHAR));
    p[0] = '"'; p[L + 1] = '"'; p[L + 2] = 0;
    return TRUE;
}
REXAPI void WINAPI rex_PathUnquoteSpacesW(LPWSTR p)
{
    int L;
    if (!p) return;
    L = wl11(p);
    if (L >= 2 && p[0] == '"' && p[L - 1] == '"') { memmove(p, p + 1, (L - 2) * sizeof(WCHAR)); p[L - 2] = 0; }
}
REXAPI BOOL WINAPI rex_PathUnExpandEnvStringsW(LPCWSTR p, LPWSTR out, UINT n)
{ (void)p; (void)out; (void)n; return FALSE; }   /* nothing to substitute: callers keep the path */
REXAPI LPWSTR WINAPI rex_StrStrIW(LPCWSTR h, LPCWSTR n)
{
    int L;
    if (!h || !n) return NULL;
    L = wl11(n);
    for (; *h; h++) {
        int i;
        for (i = 0; i < L && h[i] && up11ci(h[i]) == up11ci(n[i]); i++) ;
        if (i == L) return (LPWSTR)h;
    }
    return NULL;
}

/* ======================================================================== */
/*  ole32 / oleaut32                                                        */
/* ======================================================================== */
REXAPI LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n)
{
    typedef LPVOID (WINAPI *P)(SIZE_T);
    P h = (P)host11("OLE32.DLL", "CoTaskMemAlloc");
    return h ? h(n) : HeapAlloc(GetProcessHeap(), 0, n ? n : 1);
}
REXAPI LPVOID WINAPI rex_CoTaskMemRealloc(LPVOID p, SIZE_T n)
{
    typedef LPVOID (WINAPI *P)(LPVOID, SIZE_T);
    P h = (P)host11("OLE32.DLL", "CoTaskMemRealloc");
    if (h) return h(p, n);
    if (!p) return HeapAlloc(GetProcessHeap(), 0, n ? n : 1);
    if (!n) { HeapFree(GetProcessHeap(), 0, p); return NULL; }
    return HeapReAlloc(GetProcessHeap(), 0, p, n);
}
REXAPI void WINAPI rex_CoTaskMemFree(LPVOID p)
{
    typedef void (WINAPI *P)(LPVOID);
    P h = (P)host11("OLE32.DLL", "CoTaskMemFree");
    if (h) h(p); else if (p) HeapFree(GetProcessHeap(), 0, p);
}
/*
 * Apartment bookkeeping for hosts without CoInitializeEx (NT 3.x has no
 * OLE32 at all; NT 3.5x and Windows 95 without DCOM have CoInitialize
 * only).  Each thread's state lives in one TLS slot: bits 0-1 are the
 * apartment (1 = STA, 2 = MTA), the rest the init count.  rex_CoGetApart-
 * mentType answers from it, so code that asks for an explicit MTA (Firefox's
 * mscom::EnsureMTA asserts IsCurrentThreadExplicitMTA()) sees the apartment
 * it asked for, and a mismatched second call gets RPC_E_CHANGED_MODE as on
 * later Windows.
 */
static DWORD g_apt = 0xFFFFFFFF;          /* allocated at DLL_PROCESS_ATTACH */
void rexsh_apt_init(void) { if (g_apt == 0xFFFFFFFF) g_apt = TlsAlloc(); }
#define apt_slot() g_apt
/* 0 = not initialised by REX, 1 = STA, 2 = MTA */
int rexsh_apt_get(void)
{
    DWORD t = apt_slot();
    ULONG_PTR v = t == 0xFFFFFFFF ? 0 : (ULONG_PTR)TlsGetValue(t);
    return (v >> 2) ? (int)(v & 3) : 0;
}
REXAPI HRESULT WINAPI rex_CoInitializeEx(LPVOID r, DWORD m)
{
    typedef HRESULT (WINAPI *P)(LPVOID);
    P h = (P)host11("OLE32.DLL", "CoInitialize");
    DWORD t = apt_slot();
    ULONG_PTR v = t == 0xFFFFFFFF ? 0 : (ULONG_PTR)TlsGetValue(t);
    ULONG_PTR want = (m & 2) ? 1 : 2;              /* COINIT_APARTMENTTHREADED */
    HRESULT hr = S_OK;
    if (v >> 2) {
        if ((v & 3) != want) return (HRESULT)0x80010106L;   /* RPC_E_CHANGED_MODE */
        if (h) h(r);                               /* keeps the host's count balanced */
        hr = S_FALSE;
    } else if (h) {
        hr = h(r);
        if (FAILED(hr)) return hr;
        hr = S_OK;
    }
    if (t != 0xFFFFFFFF) TlsSetValue(t, (LPVOID)((((v >> 2) + 1) << 2) | want));
    return hr;
}
REXAPI HRESULT WINAPI rex_CoInitialize(LPVOID r) { return rex_CoInitializeEx(r, 2); }
REXAPI void WINAPI rex_CoUninitialize(void)
{
    typedef void (WINAPI *P)(void);
    P h = (P)host11("OLE32.DLL", "CoUninitialize");
    DWORD t = apt_slot();
    ULONG_PTR v = t == 0xFFFFFFFF ? 0 : (ULONG_PTR)TlsGetValue(t);
    if (v >> 2) {
        ULONG_PTR n = (v >> 2) - 1;
        TlsSetValue(t, n ? (LPVOID)((n << 2) | (v & 3)) : NULL);
    }
    if (h) h();
}
REXAPI HRESULT WINAPI rex_OleInitialize(LPVOID r)
{
    typedef HRESULT (WINAPI *P)(LPVOID);
    P h = (P)host11("OLE32.DLL", "OleInitialize");
    return h ? h(r) : S_OK;
}
REXAPI void WINAPI rex_OleUninitialize(void)
{
    typedef void (WINAPI *P)(void);
    P h = (P)host11("OLE32.DLL", "OleUninitialize");
    if (h) h();
}
HRESULT WINAPI rex_RexCoCreateInstance(const GUID *clsid, const GUID *iid, void **out);   /* shimapi16.c */
HRESULT rexsh_com_create(const GUID *c, void *outer, DWORD ctx, const GUID *iid, void **out);   /* shimapi49.c */
REXAPI HRESULT WINAPI rex_CoCreateInstance(REFCLSID c, LPUNKNOWN o, DWORD x, REFIID i, LPVOID *pv)
{
    typedef HRESULT (WINAPI *P)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID *);
    P h = (P)host11("OLE32.DLL", "CoCreateInstance");
    /* no OLE32 (NT 3.1): registered in-process servers through shimapi49.c */
    HRESULT hr = h ? h(c, o, x, i, pv) : rexsh_com_create((const GUID *)c, o, x, (const GUID *)i, pv);
    /* classes of newer Windows versions REXSHIM implements itself (shimapi16.c) */
    if (hr < 0 && !o && pv) {
        HRESULT h2 = rex_RexCoCreateInstance((const GUID *)c, (const GUID *)i, pv);
        if (h2 >= 0) return h2;
        *pv = NULL;
    }
    return hr;
}
REXAPI HRESULT WINAPI rex_CoCreateGuid(GUID *g)
{
    typedef HRESULT (WINAPI *P)(GUID *);
    P h = (P)host11("OLE32.DLL", "CoCreateGuid");
    typedef LONG (WINAPI *PB)(PVOID, PUCHAR, ULONG, ULONG);
    PB rnd = (PB)p11("REXSHIM.DLL", "BCryptGenRandom");
    if (h) return h(g);
    if (!g) return E_INVALIDARG;
    if (!rnd || rnd(NULL, (PUCHAR)g, sizeof *g, 2) < 0) {
        LARGE_INTEGER q; QueryPerformanceCounter(&q);
        g->Data1 = GetTickCount() ^ q.LowPart; g->Data2 = (WORD)GetCurrentThreadId();
        g->Data3 = (WORD)q.HighPart; *(DWORD *)g->Data4 = GetCurrentProcessId() ^ (DWORD)(ULONG_PTR)g;
    }
    g->Data3 = (WORD)((g->Data3 & 0x0FFF) | 0x4000);              /* version 4 */
    g->Data4[0] = (BYTE)((g->Data4[0] & 0x3F) | 0x80);           /* RFC 4122 */
    return S_OK;
}
static const char hx11[] = "0123456789ABCDEF";
REXAPI int WINAPI rex_StringFromGUID2(REFGUID g, LPOLESTR s, int n)
{
    WCHAR b[40]; int o = 0, i; const BYTE *d4 = g->Data4;
    DWORD v[3]; int w[3] = { 8, 4, 4 };
    if (!s || n < 39) return 0;
    v[0] = g->Data1; v[1] = g->Data2; v[2] = g->Data3;
    b[o++] = '{';
    for (i = 0; i < 3; i++) { int k; for (k = w[i] - 1; k >= 0; k--) b[o++] = (WCHAR)hx11[(v[i] >> (4 * k)) & 15]; b[o++] = '-'; }
    for (i = 0; i < 8; i++) { b[o++] = (WCHAR)hx11[d4[i] >> 4]; b[o++] = (WCHAR)hx11[d4[i] & 15]; if (i == 1) b[o++] = '-'; }
    b[o++] = '}'; b[o++] = 0;
    memcpy(s, b, o * sizeof(WCHAR));
    return o;
}
REXAPI HRESULT WINAPI rex_StringFromCLSID(REFCLSID c, LPOLESTR *p)
{
    if (!p) return E_INVALIDARG;
    *p = (LPOLESTR)rex_CoTaskMemAlloc(39 * sizeof(WCHAR));
    if (!*p) return E_OUTOFMEMORY;
    rex_StringFromGUID2(c, *p, 39);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_StringFromIID(REFIID c, LPOLESTR *p) { return rex_StringFromCLSID(c, p); }
static int hv11(WCHAR c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
REXAPI HRESULT WINAPI rex_CLSIDFromString(LPCOLESTR s, LPCLSID g)
{
    static const int pos[16] = { 1,3,5,7, 10,12, 15,17, 20,22, 25,27,29,31,33,35 };
    BYTE b[16]; int i;
    if (!s || !g) return E_INVALIDARG;
    if (wl11(s) != 38 || s[0] != '{' || s[37] != '}') return (HRESULT)0x800401F3L;   /* CO_E_CLASSSTRING */
    for (i = 0; i < 16; i++) {
        int h = hv11(s[pos[i]]), l = hv11(s[pos[i] + 1]);
        if (h < 0 || l < 0) return (HRESULT)0x800401F3L;
        b[i] = (BYTE)(h * 16 + l);
    }
    g->Data1 = ((DWORD)b[0] << 24) | ((DWORD)b[1] << 16) | ((DWORD)b[2] << 8) | b[3];
    g->Data2 = (WORD)((b[4] << 8) | b[5]); g->Data3 = (WORD)((b[6] << 8) | b[7]);
    memcpy(g->Data4, b + 8, 8);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_IIDFromString(LPCOLESTR s, LPIID g) { return rex_CLSIDFromString(s, g); }

/* PROPVARIANT: vt @0, value @8 */
REXAPI HRESULT WINAPI rex_PropVariantClear(void *pv)
{
    typedef HRESULT (WINAPI *P)(void *);
    P h = (P)host11("OLE32.DLL", "PropVariantClear");
    USHORT vt;
    if (h) return h(pv);
    if (!pv) return S_OK;
    vt = *(USHORT *)pv;
    if (vt == 31 || vt == 30) rex_CoTaskMemFree(*(void **)((BYTE *)pv + 8));      /* LPWSTR / LPSTR */
    else if (vt == 8) { typedef void (WINAPI *F)(BSTR); F f = (F)p11("REXSHIM.DLL", "SysFreeString"); if (f) f(*(BSTR *)((BYTE *)pv + 8)); }
    memset(pv, 0, 16);
    return S_OK;
}
REXAPI HRESULT WINAPI rex_PropVariantCopy(void *d, const void *s)
{
    typedef HRESULT (WINAPI *P)(void *, const void *);
    P h = (P)host11("OLE32.DLL", "PropVariantCopy");
    USHORT vt;
    if (h) return h(d, s);
    if (!d || !s) return E_INVALIDARG;
    memcpy(d, s, 16);
    vt = *(const USHORT *)s;
    if (vt == 31) {
        LPCWSTR w = *(LPCWSTR const *)((const BYTE *)s + 8); int n = wl11(w) + 1;
        LPWSTR c = (LPWSTR)rex_CoTaskMemAlloc(n * sizeof(WCHAR));
        if (!c) return E_OUTOFMEMORY;
        memcpy(c, w, n * sizeof(WCHAR));
        *(LPWSTR *)((BYTE *)d + 8) = c;
    } else if (vt > 20 && vt != 64) { memset(d, 0, 16); return (HRESULT)0x80020008L; }  /* DISP_E_BADVARTYPE */
    return S_OK;
}
REXAPI void WINAPI rex_ReleaseStgMedium(void *m)
{
    typedef void (WINAPI *P)(void *);
    P h = (P)host11("OLE32.DLL", "ReleaseStgMedium");
    if (h) h(m);
}

/* BSTR: a DWORD byte length before the characters */
REXAPI BSTR WINAPI rex_SysAllocStringLen(const OLECHAR *s, UINT n)
{
    typedef BSTR (WINAPI *P)(const OLECHAR *, UINT);
    P h = (P)host11("OLEAUT32.DLL", "SysAllocStringLen");
    DWORD *b;
    if (h) return h(s, n);
    b = (DWORD *)HeapAlloc(GetProcessHeap(), 0, 4 + (n + 1) * sizeof(OLECHAR));
    if (!b) return NULL;
    b[0] = n * sizeof(OLECHAR);
    if (s) memcpy(b + 1, s, n * sizeof(OLECHAR)); else memset(b + 1, 0, n * sizeof(OLECHAR));
    ((OLECHAR *)(b + 1))[n] = 0;
    return (BSTR)(b + 1);
}
REXAPI BSTR WINAPI rex_SysAllocString(const OLECHAR *s)
{
    typedef BSTR (WINAPI *P)(const OLECHAR *);
    P h = (P)host11("OLEAUT32.DLL", "SysAllocString");
    if (h) return h(s);
    if (!s) return NULL;
    /* Windows counts with lstrlenW, which answers 0 for a pointer it cannot
     * read: an empty string then (Process Explorer on NT 3.1 passed 8) */
    if (IsBadStringPtrW(s, 0xFFFFFFFFUL)) return rex_SysAllocStringLen(NULL, 0);
    return rex_SysAllocStringLen(s, (UINT)wl11(s));
}
REXAPI void WINAPI rex_SysFreeString(BSTR s)
{
    typedef void (WINAPI *P)(BSTR);
    P h = (P)host11("OLEAUT32.DLL", "SysFreeString");
    if (h) { h(s); return; }
    if (s) HeapFree(GetProcessHeap(), 0, (DWORD *)s - 1);
}
REXAPI UINT WINAPI rex_SysStringLen(BSTR s)
{
    typedef UINT (WINAPI *P)(BSTR);
    P h = (P)host11("OLEAUT32.DLL", "SysStringLen");
    if (h) return h(s);
    return s ? ((DWORD *)s)[-1] / sizeof(OLECHAR) : 0;
}
REXAPI void WINAPI rex_VariantInit(void *v) { if (v) memset(v, 0, 16); }
REXAPI HRESULT WINAPI rex_VariantClear(void *v)
{
    typedef HRESULT (WINAPI *P)(void *);
    P h = (P)host11("OLEAUT32.DLL", "VariantClear");
    if (h) return h(v);
    if (!v) return E_INVALIDARG;
    if (*(USHORT *)v == 8) rex_SysFreeString(*(BSTR *)((BYTE *)v + 8));
    memset(v, 0, 16);
    return S_OK;
}

/* ======================================================================== */
/*  ws2_32 over WSOCK32                                                     */
/* ======================================================================== */
typedef struct rx_addrinfo {
    int ai_flags, ai_family, ai_socktype, ai_protocol; SIZE_T ai_addrlen;
    char *ai_canonname; struct sockaddr *ai_addr; struct rx_addrinfo *ai_next;
} RX_AI;
typedef struct { short sin_family; unsigned short sin_port; unsigned long sin_addr; char zero[8]; } RX_SIN;
typedef struct { char *h_name; char **h_aliases; short h_addrtype, h_length; char **h_addr_list; } RX_HOSTENT;

static FARPROC sock11(const char *fn)
{
    FARPROC f = host11("WS2_32.DLL", fn);
    return f ? f : host11("WSOCK32.DLL", fn);
}

REXAPI UINT_PTR WINAPI rex_WSASocketW(int af, int type, int proto, PVOID info, UINT g, DWORD fl)
{
    typedef UINT_PTR (WINAPI *P)(int, int, int);
    P s = (P)sock11("socket");
    (void)info; (void)g; (void)fl;
    return s ? s(af, type, proto) : (UINT_PTR)~0;
}
REXAPI int WINAPI rex_WSAIoctl(UINT_PTR s, DWORD c, PVOID in, DWORD nin, PVOID out, DWORD nout, LPDWORD ret,
                               PVOID ov, PVOID cr)
{
    typedef void (WINAPI *P)(int);
    P se = (P)sock11("WSASetLastError");
    (void)s; (void)c; (void)in; (void)nin; (void)out; (void)nout; (void)ov; (void)cr;
    if (ret) *ret = 0;
    if (se) se(10045);                        /* WSAEOPNOTSUPP */
    return -1;
}
REXAPI int WINAPI rex_WSCGetProviderPath(LPGUID id, LPWSTR p, LPINT n, LPINT err)
{ (void)id; (void)p; (void)n; if (err) *err = 10022; return -1; }

/* ======================================================================== */
/*  msimg32 / userenv                                                        */
/* ======================================================================== */
typedef struct { LONG x, y; USHORT r, g, b, a; } RX_TRIV;
static BOOL WINAPI impl11_GradientFill(HDC dc, RX_TRIV *v, ULONG nv, PVOID mesh, ULONG nm, ULONG mode)
{
    typedef BOOL (WINAPI *P)(HDC, RX_TRIV *, ULONG, PVOID, ULONG, ULONG);
    P h = (P)host11("MSIMG32.DLL", "GradientFill");
    ULONG i;
    if (h) return h(dc, v, nv, mesh, nm, mode);
    if (mode > 1) return FALSE;                      /* triangles: not drawn */
    for (i = 0; i < nm; i++) {
        ULONG *r = (ULONG *)mesh + 2 * i; RX_TRIV *a = &v[r[0]], *b = &v[r[1]];
        LONG span = mode ? b->y - a->y : b->x - a->x, k, step = 1;
        if (span <= 0) continue;
        if (span > 256) step = span / 256;
        for (k = 0; k < span; k += step) {
            RECT rc; HBRUSH br;
            int R = (a->r + (int)((LONG)(b->r - a->r) * k / span)) >> 8;
            int G = (a->g + (int)((LONG)(b->g - a->g) * k / span)) >> 8;
            int B = (a->b + (int)((LONG)(b->b - a->b) * k / span)) >> 8;
            if (mode) SetRect(&rc, a->x, a->y + k, b->x, a->y + k + step);
            else SetRect(&rc, a->x + k, a->y, a->x + k + step, b->y);
            br = CreateSolidBrush(RGB(R, G, B));
            FillRect(dc, &rc, br);
            DeleteObject(br);
        }
    }
    return TRUE;
}
void *rexsh_dib_pre(HDC dc); void rexsh_dib_post(void *d);          /* shimapi17.c */
REXAPI BOOL WINAPI rex_GradientFill(HDC dc, RX_TRIV *v, ULONG nv, PVOID mesh, ULONG nm, ULONG mode)
{
    void *p17 = rexsh_dib_pre(dc);
    BOOL r17 = impl11_GradientFill(dc, v, nv, mesh, nm, mode);
    rexsh_dib_post(p17);
    return r17;
}

REXAPI BOOL WINAPI rex_CreateEnvironmentBlock(LPVOID *env, HANDLE tok, BOOL inh)
{
    typedef LPWCH (WINAPI *P)(void);
    LPWCH w; int n = 0; LPWCH c;
    (void)tok; (void)inh;
    if (!env) return FALSE;
    { P g = (P)host11("KERNEL32.DLL", "GetEnvironmentStringsW"); w = (g && is_nt11()) ? g() : NULL; }
    if (!w) w = rex_GetEnvironmentStringsW();
    if (!w) return FALSE;
    while (w[n] || w[n + 1]) n++;
    n += 2;
    c = (LPWCH)HeapAlloc(GetProcessHeap(), 0, n * sizeof(WCHAR));
    if (c) memcpy(c, w, n * sizeof(WCHAR));
    *env = c;
    return c != NULL;
}
REXAPI BOOL WINAPI rex_DestroyEnvironmentBlock(LPVOID env) { return env ? HeapFree(GetProcessHeap(), 0, env) : TRUE; }

/* ======================================================================== */
/*  user32 (NT 3.1) / shell32 (NT 3.5) / advapi32 / comctl32                 */
/* ======================================================================== */
DWORD WINAPI rex_GetSysColor(int i);                                 /* shimapi19.c */
REXAPI HBRUSH WINAPI rex_GetSysColorBrush(int i)
{
    static HBRUSH cache[32];
    if (i < 0 || i >= 31) return NULL;
    if (!cache[i]) cache[i] = CreateSolidBrush(rex_GetSysColor(i));  /* colours the host lacks included */
    return cache[i];
}
/* LoadImageW: shimapi41.c */
REXAPI HWND WINAPI rex_FindWindowExW(HWND p, HWND after, LPCWSTR cls, LPCWSTR title)
{
    /* NT 3.1: top-level search only (child windows by enumeration) */
    char c[256], t[512]; HWND h;
    LPCSTR cn = ((ULONG_PTR)cls >> 16) ? wa11(cls, c, sizeof c) : (LPCSTR)cls;
    LPCSTR tn = title ? wa11(title, t, sizeof t) : NULL;
    if (!p && !after) return FindWindowA(cn, tn);
    h = after ? GetWindow(after, GW_HWNDNEXT) : GetWindow(p ? p : GetDesktopWindow(), GW_CHILD);
    for (; h; h = GetWindow(h, GW_HWNDNEXT)) {
        char b[512];
        if (cn && ((ULONG_PTR)cn >> 16)) { GetClassNameA(h, b, sizeof b); if (lstrcmpiA(b, cn)) continue; }
        if (tn) { GetWindowTextA(h, b, sizeof b); if (lstrcmpA(b, tn)) continue; }
        return h;
    }
    return NULL;
}
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
REXAPI int WINAPI rex_MessageBoxIndirectW(const MSGBOXPARAMSW *p)
{
    char t[2048], c[512]; int r;
    if (!p) return 0;
    r = MessageBoxA(p->hwndOwner, wa11(p->lpszText, t, sizeof t), wa11(p->lpszCaption, c, sizeof c), p->dwStyle);
    rexsh_trace("MessageBoxIndirectW", t, (DWORD)r, r ? 0 : GetLastError());
    return r;
}

const char *rexsh_lfn_a(const char *in, char *out, int cap, int create);   /* shimapi90.c */
/* A text file in UTF-8 (with its byte-order mark) opened on NT 3.x: the
 * system's Notepad reads only the ANSI code page and showed the byte-order mark and
 * two characters for every accented one (HxD's readme from its setup's
 * Finish page, NT 3.1).  A copy in the ANSI code page is opened instead,
 * in %TEMP%\REXTXT\ under the same name.  1: f names the copy. */
static int utf8txt11(char *f, int cap)
{
    static const char *const ext[] = { ".txt", ".log", ".md", ".nfo", ".csv" };
    DWORD v = GetVersion(), n = 0, got = 0, w = 0; int L = lstrlenA(f), i, ok = 0, k;
    HANDLE h; BYTE *b = NULL; WCHAR *u = NULL; char *a = NULL, out[MAX_PATH]; const char *base;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || L < 4) return 0;
    for (i = 0, k = 0; i < (int)(sizeof ext / sizeof ext[0]); i++) {
        int e = lstrlenA(ext[i]);
        if (L > e && !lstrcmpiA(f + L - e, ext[i])) k = 1;
    }
    if (!k) return 0;
    h = CreateFileA(f, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    n = GetFileSize(h, NULL);
    if (n >= 3 && n < 8UL * 1024 * 1024 && (b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, n)) != NULL)
        ReadFile(h, b, n, &got, NULL);
    CloseHandle(h);
    if (!b) return 0;
    if (got == n && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF &&
        (u = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (n + 1) * sizeof(WCHAR))) != NULL) {
        DWORD p = 3;
        while (p < n) {                                   /* UTF-8 -> UTF-16 (NT 3.x has no CP_UTF8) */
            DWORD c = b[p], need = 0, cp;
            if (c < 0x80) need = 0; else if ((c & 0xE0) == 0xC0) { need = 1; c &= 0x1F; }
            else if ((c & 0xF0) == 0xE0) { need = 2; c &= 0x0F; } else if ((c & 0xF8) == 0xF0) { need = 3; c &= 0x07; }
            else { u[w++] = '?'; p++; continue; }
            if (p + need >= n + (need ? 0 : 1)) { u[w++] = '?'; break; }
            cp = c;
            for (k = 1; k <= (int)need; k++) cp = (cp << 6) | (b[p + k] & 0x3F);
            p += need + 1;
            if (cp >= 0x10000) { cp -= 0x10000; u[w++] = (WCHAR)(0xD800 + (cp >> 10)); u[w++] = (WCHAR)(0xDC00 + (cp & 0x3FF)); }
            else u[w++] = (WCHAR)cp;
        }
        a = (char *)HeapAlloc(GetProcessHeap(), 0, w * 2 + 2);
        if (a) {
            int an = w ? WideCharToMultiByte(CP_ACP, 0, u, (int)w, a, (int)(w * 2 + 2), NULL, NULL) : 0;
            DWORD tl = GetTempPathA(MAX_PATH - 40, out);
            for (base = f + L; base > f && base[-1] != '\\' && base[-1] != '/' && base[-1] != ':'; base--) ;
            if (tl && tl < MAX_PATH - 40 && lstrlenA(base) < 30) {
                if (out[tl - 1] != '\\') lstrcatA(out, "\\");
                lstrcatA(out, "REXTXT"); CreateDirectoryA(out, NULL);
                lstrcatA(out, "\\"); lstrcatA(out, base);
                h = CreateFileA(out, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
                if (h != INVALID_HANDLE_VALUE) {
                    DWORD wr = 0;
                    ok = WriteFile(h, a, (DWORD)an, &wr, NULL) && wr == (DWORD)an;
                    CloseHandle(h);
                    if (ok && lstrlenA(out) < cap) { lstrcpyA(f, out); rexsh_trace("UTF-8 text opened as an ANSI copy", out, (DWORD)an, 0); }
                    else ok = 0;
                }
            }
        }
    }
    if (a) HeapFree(GetProcessHeap(), 0, a);
    if (u) HeapFree(GetProcessHeap(), 0, u);
    HeapFree(GetProcessHeap(), 0, b);
    return ok;
}
REXAPI BOOL WINAPI rex_ShellExecuteExW(LPSHELLEXECUTEINFOW e)
{
    typedef HINSTANCE (WINAPI *P)(HWND, LPCSTR, LPCSTR, LPCSTR, LPCSTR, INT);
    P s = (P)host11("SHELL32.DLL", "ShellExecuteA");
    char v[64], f[MAX_PATH * 2], p[1024], d[MAX_PATH]; HINSTANCE r;
    if (!e || !s) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    v[0] = f[0] = p[0] = d[0] = 0;
    wa11(e->lpVerb, v, sizeof v); wa11(e->lpFile, f, sizeof f); wa11(e->lpParameters, p, sizeof p);
    wa11(e->lpDirectory, d, sizeof d);
    {   /* long names on NT 3.1's FAT (shimapi90.c) */
        char t[MAX_PATH * 2]; const char *m;
        m = rexsh_lfn_a(f, t, sizeof t, 0); if (m == t) lstrcpyA(f, t);
        m = rexsh_lfn_a(d, t, sizeof t, 0); if (m == t && lstrlenA(t) < MAX_PATH) lstrcpyA(d, t);
    }
    /* "runas" asks Vista's UAC for elevation; NT 3.x has no such step and no
     * Run As dialog: the program is opened with the rights the user has
     * (measured: ImDisk Toolkit's setup, told it runs on Windows 7 by the
     * compatibility mode, restarts itself with "runas" and waits for it) */
    if (!lstrcmpiA(v, "runas")) v[0] = 0;
    if ((!v[0] || !lstrcmpiA(v, "open")) && f[0] != '"') utf8txt11(f, sizeof f);
    if (e->fMask & 0x40) e->hProcess = NULL;
    /* SEE_MASK_NOCLOSEPROCESS for a program ("open" or no verb): started
     * here, so the caller gets the process handle it waits on (setup
     * programs: ExecWait, "launch the program when setup ends") */
    if ((e->fMask & 0x40) && (!v[0] || !lstrcmpiA(v, "open"))) {
        int n = lstrlenA(f);
        if (n > 4 && (!lstrcmpiA(f + n - 4, ".exe") || !lstrcmpiA(f + n - 4, ".com"))) {
            char *cl = (char *)HeapAlloc(GetProcessHeap(), 0, MAX_PATH * 2 + 1100);
            STARTUPINFOA si; PROCESS_INFORMATION pi; BOOL ok;
            if (!cl) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
            wsprintfA(cl, f[0] == '"' ? "%s%s%s" : "\"%s\"%s%s", f, p[0] ? " " : "", p);
            memset(&si, 0, sizeof si); si.cb = sizeof si;
            si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = (WORD)e->nShow;
            ok = CreateProcessA(NULL, cl, NULL, NULL, FALSE, 0, NULL, d[0] ? d : NULL, &si, &pi);
            HeapFree(GetProcessHeap(), 0, cl);
            if (ok) {
                CloseHandle(pi.hThread);
                e->hProcess = pi.hProcess;
                e->hInstApp = (HINSTANCE)(ULONG_PTR)42;
                return TRUE;
            }
        }
    }
    r = s(e->hwnd, v[0] ? v : NULL, f, p[0] ? p : NULL, d[0] ? d : NULL, e->nShow);
    e->hInstApp = r;
    return (INT_PTR)r > 32;
}
/* SHGetSpecialFolderLocation, SHGetPathFromIDListW, SHGetFileInfoW, SHBrowseForFolderW: shimapi50.c */
/* SHFileOperationW: shimapi21.c */
REXAPI void WINAPI rex_SHChangeNotify(LONG e, UINT f, LPCVOID a, LPCVOID b) { (void)e; (void)f; (void)a; (void)b; }

/* CryptoAPI on systems without it: the hash provider of shimapi9.c
 * (CryptAcquireContextA, CryptReleaseContext, CryptCreateHash, CryptHashData,
 * CryptGetHashParam, CryptSetHashParam, CryptDestroyHash, CryptDuplicateHash).
 * It has no keys: */
BOOL WINAPI rex_CryptAcquireContextA(ULONG_PTR *h, LPCSTR c, LPCSTR p, DWORD t, DWORD f);
REXAPI BOOL WINAPI rex_CryptDestroyKey(ULONG_PTR k) { (void)k; return TRUE; }
REXAPI BOOL WINAPI rex_CryptVerifySignatureA(ULONG_PTR h, const BYTE *s, DWORD n, ULONG_PTR k, LPCSTR d, DWORD f)
{ (void)h; (void)s; (void)n; (void)k; (void)d; (void)f; SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
REXAPI BOOL WINAPI rex_CryptGenRandom(ULONG_PTR h, DWORD n, BYTE *b)
{
    typedef LONG (WINAPI *PB)(PVOID, PUCHAR, ULONG, ULONG);
    PB rnd = (PB)p11("REXSHIM.DLL", "BCryptGenRandom");
    (void)h;
    return rnd && rnd(NULL, b, n, 2) >= 0;
}
REXAPI BOOL WINAPI rex_ImpersonateLoggedOnUser(HANDLE t) { (void)t; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
REXAPI BOOL WINAPI rex_DuplicateTokenEx(HANDLE t, DWORD a, PVOID sa, int il, int ty, PHANDLE o)
{ (void)t; (void)a; (void)sa; (void)il; (void)ty; if (o) *o = NULL; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
/* SetSecurityInfo and the other access-control helpers: shimapi24.c */

REXAPI PVOID WINAPI rex_ImageList_Create(int cx, int cy, UINT f, int n, int g) { (void)cx; (void)cy; (void)f; (void)n; (void)g; return NULL; }
REXAPI int WINAPI rex_ImageList_AddMasked(PVOID il, HBITMAP b, COLORREF c) { (void)il; (void)b; (void)c; return -1; }
REXAPI BOOL WINAPI rex_ImageList_Destroy(PVOID il) { (void)il; return TRUE; }

/* ======================================================================== */
/*  NT 3.x: wide / security calls 9x gets from REXUNI                       */
/* ======================================================================== */
REXAPI void WINAPI rex_GetSystemTimeAsFileTime(LPFILETIME ft)
{
    SYSTEMTIME st;
    GetSystemTime(&st);
    SystemTimeToFileTime(&st, ft);
}
REXAPI LPWSTR WINAPI rex_lstrcpynW(LPWSTR d, LPCWSTR s, int n) { if (d) wcp11(d, s ? s : L"", n); return d; }
REXAPI BOOL WINAPI rex_CreateHardLinkW(LPCWSTR n, LPCWSTR e, LPSECURITY_ATTRIBUTES sa)
{ (void)n; (void)e; (void)sa; SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
typedef BOOL (CALLBACK *RX11_LOCW)(LPWSTR);
static RX11_LOCW g_l11; static CRITICAL_SECTION g_l11cs; static LONG g_l11i;
static BOOL CALLBACK l11_cb(LPSTR s) { WCHAR w[32]; aw11(s, w, 32); return g_l11(w); }
REXAPI BOOL WINAPI rex_EnumSystemLocalesW(RX11_LOCW fn, DWORD f)
{
    typedef BOOL (WINAPI *PA)(LOCALE_ENUMPROCA, DWORD);
    PA a = (PA)host11("KERNEL32.DLL", "EnumSystemLocalesA");
    BOOL r;
    if (!fn) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!a) { WCHAR w[16]; wcp11(w, L"00000409", 16); fn(w); return TRUE; }   /* NT 3.1 */
    rexl_cs_once(&g_l11i, &g_l11cs);
    EnterCriticalSection(&g_l11cs);
    g_l11 = fn;
    r = a(l11_cb, f);
    LeaveCriticalSection(&g_l11cs);
    return r;
}
REXAPI BOOL WINAPI rex_CryptAcquireContextW(ULONG_PTR *h, LPCWSTR c, LPCWSTR p, DWORD t, DWORD f)
{
    typedef BOOL (WINAPI *P)(ULONG_PTR *, LPCSTR, LPCSTR, DWORD, DWORD);
    P a = (P)host11("ADVAPI32.DLL", "CryptAcquireContextA");
    char x[256], y[256];
    if (!a) return rex_CryptAcquireContextA(h, NULL, NULL, t, f);
    return a(h, wa11(c, x, sizeof x), wa11(p, y, sizeof y), t, f);
}
REXAPI BOOL WINAPI rex_CryptSignHashW(ULONG_PTR h, DWORD k, LPCWSTR d, DWORD f, BYTE *s, DWORD *n)
{
    typedef BOOL (WINAPI *P)(ULONG_PTR, DWORD, LPCSTR, DWORD, BYTE *, DWORD *);
    P a = (P)host11("ADVAPI32.DLL", "CryptSignHashA");
    (void)d;
    if (!a) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    return a(h, k, NULL, f, s, n);
}
/* GetSecurityInfo, Get/SetNamedSecurityInfo, SetEntriesInAcl: shimapi24.c */
REXAPI void WINAPI rex_BuildTrusteeWithSidW(PVOID t, PSID s)
{
    if (!t) return;
    memset(t, 0, 20);
    ((PVOID *)t)[4] = s;            /* TRUSTEE_IS_SID, ptstrName = sid */
}
REXAPI BOOL WINAPI rex_LogonUserW(LPCWSTR u, LPCWSTR d, LPCWSTR p, DWORD t, DWORD pr, PHANDLE h)
{ (void)u; (void)d; (void)p; (void)t; (void)pr; if (h) *h = NULL; SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
REXAPI BOOL WINAPI rex_CreateProcessAsUserW(HANDLE tok, LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES pa,
                                           LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD f, LPVOID env, LPCWSTR dir,
                                           LPSTARTUPINFOW si, LPPROCESS_INFORMATION pi)
{
    typedef BOOL (WINAPI *PU)(HANDLE, LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD,
                              LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION);
    typedef BOOL (WINAPI *PC)(LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD,
                              LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION);
    if (!is_nt11()) {
        PC u = (PC)p11("REXUNI.DLL", "CreateProcessW");
        if (!u) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
        return u(app, cmd, pa, ta, inh, f, env, dir, si, pi);
    }
    if (tok) {                                        /* another user's: the system's own (NT 3.51 and later) */
        PU h = (PU)host11("ADVAPI32.DLL", "CreateProcessAsUserW");
        if (h) return h(tok, app, cmd, pa, ta, inh, f & ~0x00080000UL, env, dir, si, pi);
    }
    {   /* no token, or none the system could use: as the program's own child -
         * through REXCORE's CreateProcess, which prepares the program and
         * knows RetroExtender's stand-ins for system tools.  ReactOS's
         * msi.dll starts "<system>\\msiexec.exe -Embedding" with this function
         * and no token, and waits for it without looking at the result
         * (measured on NT 3.1: Office 2007's installation stood still) */
        HMODULE c = GetModuleHandleA("REXCORE.DLL");
        PC r = c ? (PC)GetProcAddress(c, "CreateProcessW") : NULL;
        if (r) return r(app, cmd, pa, ta, inh, f & ~0x00080000UL, env, dir, si, pi);
    }
    return CreateProcessW(app, cmd, pa, ta, inh, f & ~0x00080000UL, env, dir, si, pi);
}
