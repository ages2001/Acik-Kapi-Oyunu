/*
 * shimapi11.c - RetroExtender missing-API implementations, batch 11
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * NT 3.1 / 3.5 / 3.51 and Windows 95 RTM: whole DLLs and NT 4-era calls the
 * oldest systems lack, with real implementations wherever the work can be
 * done with what they do have (each function first uses the host's own
 * export when there is one, so a DLL repointed here never loses features):
 *
 *   kernel32  NT 3.1: GetVersionExA/W, Free/GetEnvironmentStrings*,
 *             DisableThreadLibraryCalls, FreeLibraryAndExitThread,
 *             Get/SetHandleInformation, affinity, Heap* extras,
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
 *   ws2_32    WSCGetProviderPath (Winsock 2 itself: shimapi183.c)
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
#include "rexgtr.h"
void rexsh_fls_thread(void);                             /* shimapi208.c */
#include "rexlegacy.h"
#include "rexvol.h"

#define REXAPI
static FARPROC p11(const char *dll, const char *fn)
{
    HMODULE m = GetModuleHandleA(dll);
    if (!m) m = rexsh_host_lib(dll);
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
LONG WINAPI rex_BCryptGenRandom(PVOID h, PUCHAR buf, ULONG n, ULONG flags);      /* shimapi9.c */
void WINAPI rex_SysFreeString(BSTR s);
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

#if defined(__WATCOMC__) && !defined(_WIN64)
void *teb11_(void);
#pragma aux teb11_ = "mov eax, fs:[18h]" value [eax] modify exact [eax];
#define REX4_TEB11() teb11_()
#else
#define REX4_TEB11() ((void *)NtCurrentTeb())
#endif
/* Windows NT: PEB, process parameters, environment (offsets 30h, 10h, 48h: the
 * same from NT 3.1 on); taken when it begins like the ANSI block does */
static LPWCH env11(void)
{
#if defined(_WIN64)
    return NULL;
#else
    typedef LPCH (WINAPI *P)(void);
    BYTE *p; WCHAR *e, *w; int n = 0, i; LPCH a; P g;
    if (GetVersion() & 0x80000000UL) return NULL;
    p = *(BYTE **)((BYTE *)REX4_TEB11() + 0x30); if (IsBadReadPtr(p, 0x14)) return NULL;
    p = *(BYTE **)(p + 0x10); if (IsBadReadPtr(p, 0x4C)) return NULL;
    e = *(WCHAR **)(p + 0x48); if (!e || IsBadReadPtr(e, 4)) return NULL;
    g = (P)host11("KERNEL32.DLL", "GetEnvironmentStrings"); a = g ? g() : NULL;      /* (the one name NT 3.1 has) */
    for (i = 0; a && i < 8 && a[i] && (BYTE)a[i] < 128; i++) if (e[i] != (WCHAR)a[i]) return NULL;
    while (e[n] || e[n + 1]) n++;
    n += 2;
    w = (LPWCH)HeapAlloc(GetProcessHeap(), 0, n * sizeof(WCHAR));
    if (w) memcpy(w, e, n * sizeof(WCHAR));
    return w;
#endif
}
REXAPI LPWCH WINAPI rex_GetEnvironmentStringsW(void)
{
    typedef LPCH (WINAPI *P)(void);
    P g = (P)host11("KERNEL32.DLL", "GetEnvironmentStringsA");
    LPCH a; int n = 0; LPWCH w;
    /* the process's own block, in UTF-16: what an ANSI copy cannot hold stays */
    if ((w = env11()) != NULL) return w;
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
REXAPI void WINAPI rex_FreeLibraryAndExitThread(HMODULE m, DWORD c) { rexsh_fls_thread(); FreeLibrary(m); ExitThread(c); }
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
/* HANDLE_FLAG_PROTECT_FROM_CLOSE: these systems do not know it.  Where every
 * CloseHandle of the program comes through REXSHIM it is kept here, and
 * CloseHandle (shimapi26.c) refuses such a handle. */
static HANDLE g_keep11[64]; static volatile LONG g_nkeep11;
static int keeps11(void) { static int v = -1; if (v < 0) { DWORD x = GetVersion(); v = (x & 0x80000000UL) || LOWORD(x) == 0x0A03; } return v; }            /* Windows 9x and NT 3.1 */
int rexsh_kept(HANDLE h) { int i; if (!g_nkeep11) return 0; for (i = 0; i < 64; i++) if (g_keep11[i] == h) return 1; return 0; }
static BOOL keep11(HANDLE h, int on)
{
    int i, at = -1;
    for (i = 0; i < 64; i++) { if (g_keep11[i] == h) { if (!on) { g_keep11[i] = NULL; InterlockedDecrement((LONG *)&g_nkeep11); } return TRUE; } if (at < 0 && !g_keep11[i]) at = i; }
    if (!on) return TRUE;
    if (at < 0 || !keeps11()) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    g_keep11[at] = h; InterlockedIncrement((LONG *)&g_nkeep11);
    return TRUE;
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
        *f = v | (rexsh_kept(h) ? HANDLE_FLAG_PROTECT_FROM_CLOSE : 0);
        SetLastError(0);
        return TRUE;
    }
    if (g_hi9 < 0) ht9_learn();
    if (g_hi9 <= 0) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
    {
        DWORD *e = ht9_entry(h, g_hi9);
        if (!e || !e[1]) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
        *f = ((e[0] & 0x80000000UL) ? HANDLE_FLAG_INHERIT : 0) | (rexsh_kept(h) ? HANDLE_FLAG_PROTECT_FROM_CLOSE : 0);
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
        if (mask & HANDLE_FLAG_PROTECT_FROM_CLOSE) { DWORD i; if (!rex_GetHandleInformation(h, &i)) return FALSE; if (!keep11(h, (flags & HANDLE_FLAG_PROTECT_FROM_CLOSE) != 0)) return FALSE; }
        if (!(mask & HANDLE_FLAG_INHERIT)) return TRUE;
        if (g_hint < 0) hnt_learn();
        if (g_hint <= 0) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE; }
        if (!hnt_query(h, &cur)) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
        if (cur == (flags & HANDLE_FLAG_INHERIT)) return TRUE;
        return hnt_replace(h, (flags & HANDLE_FLAG_INHERIT) != 0);
    }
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
    return mask & HANDLE_FLAG_PROTECT_FROM_CLOSE ? keep11(h, (flags & HANDLE_FLAG_PROTECT_FROM_CLOSE) != 0) : TRUE;
}
/* GetProcessHeaps, HeapWalk: shimapi67.c */
/* AreFileApisANSI, PathUnExpandEnvStrings: shimapi234.c */

/* ---- user-mode I/O completion ports -----------------------------------
 *
 * Windows NT 3.1 and Windows 9x have no I/O completion ports.  A port here is
 * a queue of packets and a semaphore.  Packets come from two sides:
 *
 *   - PostQueuedCompletionStatus, as on a real port;
 *   - overlapped I/O on a file handle associated with the port (NT 3.1 only:
 *     it has overlapped I/O, 9x has none for files and pipes).  ReadFile,
 *     WriteFile, ConnectNamedPipe, DeviceIoControl and TransactNamedPipe are
 *     bound to REXSHIM there; for an associated handle a thread of REXSHIM's
 *     begins the transfer and turns its end into a packet (shimapi57.c) -
 *     byte count from the OVERLAPPED, the port's key for the handle, and the
 *     error of a failed operation, which GetQueuedCompletionStatus reports
 *     the way a real port does (FALSE with the OVERLAPPED returned).  An
 *     OVERLAPPED whose hEvent has the low bit set is left alone (the
 *     documented way to keep an operation off the port).  CloseHandle (also
 *     bound) ends an association and closes a port.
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
#define RX_ASSOC_MAX 512
#define RX_PORTS_MAX 32
static RX_ASSOC g_assoc[RX_ASSOC_MAX]; static volatile LONG g_nassoc;
static RX_PORT *g_ports[RX_PORTS_MAX]; static volatile LONG g_nports;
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

/* SetFileCompletionNotificationModes (Windows Vista): what a program does not
 * want to hear about an operation that is finished at once - no packet (1), the
 * file itself not signalled (2: it is not, in any case, when there is an event).
 * libuv, Go's and Rust's runtimes take the short way when this works.  Here, on
 * ports that are REXSHIM's own; a port of the system queues its packets whatever
 * is asked, so there the answer is no. */
static struct { HANDLE h; BYTE m; } g_modes[RX_ASSOC_MAX]; static volatile LONG g_nmodes;
int rexsh_sock_is(HANDLE h, int *ours); int rexsh_afd_isdev(HANDLE h);                /* shimapi183.c, shimapi264.c */
int rexsh_port_mode(HANDLE h)
{
    int i, m = 0;
    if (!g_nmodes) return 0;
    plock11();
    for (i = 0; i < RX_ASSOC_MAX; i++) if (g_modes[i].h == h) { m = g_modes[i].m; break; }
    punlock11();
    return m;
}
REXAPI BOOL WINAPI rex_SetFileCompletionNotificationModes(HANDLE h, UCHAR m)
{
    typedef BOOL (WINAPI *P)(HANDLE, UCHAR); P f = (P)host11("KERNEL32.DLL", "SetFileCompletionNotificationModes"); int i, at = -1; DWORD t;
    if (f) return f(h, m);
    if (m & ~3) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    /* a socket of REX's own (no TCP/IP) is no file for the system: GetFileType said "unknown", and libuv could not listen (Node.js 22: EBADF) */
    if (!(host11("NTDLL.DLL", "NtSetIoCompletion") && rexsh_sock_is(h, &i))) {
        SetLastError(0); t = GetFileType(h);
        if (t == FILE_TYPE_UNKNOWN && GetLastError()) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    }
    /* 2 alone asks that a finished operation does not signal the file itself.  Nobody who asks for that waits on the file, and there is
     * nothing else to be seen of it (wepoll in Java's NIO.DLL asks so for its \Device\Afd and has no second way when the answer is no) */
    if (m == 2 && host11("NTDLL.DLL", "NtSetIoCompletion")) return TRUE;
    if (host11("NTDLL.DLL", "NtSetIoCompletion") && !rexsh_sock_is(h, &i)) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
    plock11();
    for (i = 0; i < RX_ASSOC_MAX; i++) { if (g_modes[i].h == h) { at = i; break; } if (at < 0 && !g_modes[i].h) at = i; }
    if (at >= 0) { if (!g_modes[at].h) { g_modes[at].h = h; g_nmodes++; } g_modes[at].m |= m; }                /* (once set they stay) */
    punlock11();
    if (at < 0) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    return TRUE;
}
void rexsh_io_closed(HANDLE h);                          /* shimapi57.c */
/* CloseHandle on these hosts: 1 = it was a port (closed), 0 = go on with the real call */
int rexsh_port_close(HANDLE h)
{
    int i, was = 0;
    if (!g_nassoc && !g_nports && !g_nmodes) return 0;
    if (g_nassoc) rexsh_io_closed(h);                    /* transfers on it that were not begun yet never are */
    plock11();
    if (g_nmodes) for (i = 0; i < RX_ASSOC_MAX; i++) if (g_modes[i].h == h) { g_modes[i].h = NULL; g_modes[i].m = 0; g_nmodes--; break; }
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
/* Windows NT 3.5 and 3.51 have ports of their own, but their Winsock 1.1 no
 * overlapped operations: those are shimapi183.c's, and so are their packets.
 * NtSetIoCompletion puts them into the system's port, with the status that
 * GetQueuedCompletionStatus makes an error of. */
static const struct { DWORD w; DWORD st; } PST11[] = { { 995, 0xC0000120UL }, { 64, 0xC000020DUL }, { 1236, 0xC0000241UL }, { 1225, 0xC0000236UL }, { 121, 0xC00000B5UL }, { 1231, 0xC000023CUL },
    { 1232, 0xC000023DUL }, { 1229, 0xC0000140UL }, { 233, 0xC00000B0UL }, { 234, 0x80000005UL }, { 5, 0xC0000022UL }, { 87, 0xC000000DUL }, { 6, 0xC0000008UL }, { 0, 0xC0000001UL } };
void rexsh_port_queue(void *port, DWORD bytes, ULONG_PTR key, LPOVERLAPPED ov, DWORD err)
{
    typedef LONG (WINAPI *P)(HANDLE, ULONG_PTR, PVOID, LONG, ULONG_PTR); static P f; int i;
    if (port_live11(port) || !is_nt11()) { post11((RX_PORT *)port, bytes, key, ov, err); return; }
    if (!f) f = (P)host11("NTDLL.DLL", "NtSetIoCompletion");
    for (i = 0; PST11[i].w && PST11[i].w != err; i++) ;
    if (f) f((HANDLE)port, key, ov, err ? (LONG)PST11[i].st : 0, bytes);
}
static HANDLE sysport11(HANDLE file, HANDLE port, ULONG_PTR key, DWORD conc)          /* the system has ports */
{
    typedef HANDLE (WINAPI *P)(HANDLE, HANDLE, ULONG_PTR, DWORD); P f = (P)host11("KERNEL32.DLL", "CreateIoCompletionPort"); int i, ours = 1; HANDLE made = NULL;
    if (file == INVALID_HANDLE_VALUE || !file || !(rexsh_sock_is(file, &ours) || rexsh_afd_isdev(file))) return f(file, port, key, conc);
    plock11();
    for (i = 0; i < RX_ASSOC_MAX && !(g_assoc[i].port && g_assoc[i].h == file); i++) ;
    punlock11();
    if (i < RX_ASSOC_MAX) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (!port && (port = made = f(INVALID_HANDLE_VALUE, NULL, 0, conc)) == NULL) return NULL;
    /* The system's own socket is not given to the port as well: from then on WSOCK32's window messages for it no longer say that data
     * or a connection is there, and those are what the operations wait for (measured on NT 3.51 with TCP/IP: WS2TEST stopped at the
     * first receive, Node.js at its first connection). */
    plock11();
    for (i = 0; i < RX_ASSOC_MAX && g_assoc[i].port; i++) ;
    if (i < RX_ASSOC_MAX) { g_assoc[i].h = file; g_assoc[i].port = (RX_PORT *)port; g_assoc[i].key = key; InterlockedIncrement((LONG *)&g_nassoc); }
    punlock11();
    if (i == RX_ASSOC_MAX) { if (made) CloseHandle(made); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    SetLastError(0);
    return port;
}
int rexsh_port35_override(const char *name)
{
    static int is = -1;
    if (is < 0) { DWORD v = GetVersion(); is = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) >= 50; }
    return is && !rexl_ncmp(name, "CreateIoCompletionPort");
}
int rexsh_p9_is(HANDLE h);
int rexsh_p9_known(HANDLE h);
int rexsh_p9_cancel(HANDLE h, LPOVERLAPPED ov, int anythread);

int rexsh_port_close(HANDLE h);
REXAPI HANDLE WINAPI rex_CreateIoCompletionPort(HANDLE file, HANDLE port, ULONG_PTR key, DWORD conc)
{
    RX_PORT *p; int i;
    if (is_nt11() && host11("KERNEL32.DLL", "CreateIoCompletionPort")) return sysport11(file, port, key, conc);
    if (port && !port_live11(port)) { SetLastError(ERROR_INVALID_HANDLE); return NULL; }
    if (port && file == INVALID_HANDLE_VALUE) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (file != INVALID_HANDLE_VALUE && is_nt11()) {
        /* a file opened for synchronous transfers cannot have a port (FileModeInformation) */
        typedef LONG (WINAPI *Q)(HANDLE, PVOID, PVOID, ULONG, int); Q q = (Q)host11("NTDLL.DLL", "NtQueryInformationFile"); ULONG io[2], mode = 0;
        if (q && q(file, io, &mode, sizeof mode, 16) >= 0 && (mode & 0x30 /* FILE_SYNCHRONOUS_IO_ALERT, _NONALERT */)) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    }
    if (file != INVALID_HANDLE_VALUE && !port) {    /* a port for this file: made, then the file goes to it */
        port = rex_CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, conc);
        if (!port) return NULL;
        if (rex_CreateIoCompletionPort(file, port, key, conc)) { SetLastError(0); return port; }
        { DWORD e = GetLastError(); rexsh_port_close(port); SetLastError(e); }
        return NULL;
    }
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
/* CancelIo: shimapi57.c */
BOOL WINAPI rex_CopyFileW(LPCWSTR s, LPCWSTR d, BOOL fail);
/* GetDiskFreeSpaceEx takes any directory of the volume; the GetDiskFreeSpace
 * it is built on here (NT 3.x, Windows 95 RTM) only the root ("E:\", or
 * "\\server\share\"), and answers ERROR_INVALID_NAME for anything else.
 * root11() cuts a path down to that root; NULL = current drive stays NULL.
 * A volume's name ("\\?\Volume{..}\", shimapi213.c) is its drive. */
REXVOL_MATCH(char, vol11)
static const char *root11(const char *path, char *out, int cap)
{
    int i, n = 0;
    if (!path || !path[0]) return NULL;
    if (path[0] == '\\' && path[1] == '\\' && path[2] == '?' && path[3] == '\\') {   /* device syntax */
        char v = vol11(path + 4);
        if (v) { out[0] = v; out[1] = ':'; out[2] = '\\'; out[3] = 0; return out; }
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
    if (ex) { ULARGE_INTEGER x; return ex(dir, avail ? avail : &x, total ? total : &x, fr ? fr : &x); }    /* 95 OSR2, NT 4.0 and later (NT 4.0 SP1 writes through a NULL: BOOTICE) */
    if (!GetDiskFreeSpaceA(root11(dir, r, sizeof r), &spc, &bps, &nfree, &ntot)) return FALSE;
    cl = (ULONGLONG)spc * bps;
    if (avail) avail->QuadPart = cl * nfree;
    if (total) total->QuadPart = cl * ntot;
    if (fr) fr->QuadPart = cl * nfree;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetDiskFreeSpaceExW(LPCWSTR dir, PULARGE_INTEGER avail, PULARGE_INTEGER total, PULARGE_INTEGER fr)
{
    typedef BOOL (WINAPI *P)(LPCWSTR, PULARGE_INTEGER, PULARGE_INTEGER, PULARGE_INTEGER);
    char a[MAX_PATH * 2]; static P ex; static int asked;
    if (!asked) { asked = 1; if (!(GetVersion() & 0x80000000UL)) ex = (P)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetDiskFreeSpaceExW"); }
    if (ex) { ULARGE_INTEGER x; return ex(dir, avail ? avail : &x, total ? total : &x, fr ? fr : &x); }
    return rex_GetDiskFreeSpaceExA(dir ? pa11(dir, a, sizeof a) : NULL, avail, total, fr);
}

/* shell32's name for the same query */
REXAPI BOOL WINAPI rex_SHGetDiskFreeSpaceExA(LPCSTR dir, PULARGE_INTEGER avail, PULARGE_INTEGER total, PULARGE_INTEGER fr)
{ return rex_GetDiskFreeSpaceExA(dir, avail, total, fr); }
REXAPI BOOL WINAPI rex_SHGetDiskFreeSpaceExW(LPCWSTR dir, PULARGE_INTEGER avail, PULARGE_INTEGER total, PULARGE_INTEGER fr)
{ return rex_GetDiskFreeSpaceExW(dir, avail, total, fr); }

BOOL WINAPI rex_GetFileAttributesExW(LPCWSTR f, int lvl, LPVOID info);
REXAPI BOOL WINAPI rex_GetFileAttributesExA(LPCSTR f, int lvl, LPVOID info)
{
    WIN32_FIND_DATAA fd; HANDLE h; WIN32_FILE_ATTRIBUTE_DATA *d = (WIN32_FILE_ATTRIBUTE_DATA *)info;
    DWORD at;
    if (lvl != 0 || !f || !info) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (is_nt11()) { WCHAR w[MAX_PATH * 2]; if (MultiByteToWideChar(CP_ACP, 0, f, -1, w, MAX_PATH * 2)) return rex_GetFileAttributesExW(w, lvl, info); }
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
/* A file REX has prepared in place is read as it was before (shimapi167.c, on
 * NT 3.x): its size and time are those of the original then, too.  The .NET
 * Framework 4.5 and later compare what the path says with what the open file
 * says - System.Data and every other assembly with machine code in it "could
 * not be loaded" (80131621h). */
const WCHAR *rexsh_orig_w(const WCHAR *p, WCHAR *out);
const WCHAR *rexsh_devpath(const WCHAR *in, WCHAR *buf, int cap);
static const WCHAR *orig11(const WCHAR *f, WCHAR *b, WCHAR *o)
{
    DWORD v = GetVersion(); const WCHAR *p, *q;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) > 3) return f;
    p = rexsh_devpath(f, b, MAX_PATH * 2); q = rexsh_orig_w(p, o);
    return q != p ? q : f;
}
/* NT 4.0, 2000, XP: a program that looks after its own files - Steam's client at each start - is told the size and the
 * time a program or DLL had before REX prepared it, as NT 3.x's functions have done all along: "steam.exe is 4722688 bytes,
 * expected 4718744", and it loaded its update again (measured on XP). */
static const WCHAR *exe11(LPCWSTR f, WCHAR *b)                 /* the original of a prepared program, or f; b: MAX_PATH * 2 */
{
    int n = f ? lstrlenW(f) : 0, i, k; DWORD v = GetVersion();
    static const WCHAR X[][4] = { { 'e','x','e',0 }, { 'd','l','l',0 }, { 'o','c','x',0 }, { 'c','p','l',0 } };
    if (n > 6 && f[0] == '\\' && f[1] == '\\' && f[2] == '?' && f[3] == '\\' && f[5] == ':') { const WCHAR *q = exe11(f + 4, b); return q == f + 4 ? f : q; }      /* "\\?\C:\..." */
    if (n < 5 || n >= MAX_PATH || f[n - 4] != '.' || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 4 || LOBYTE(LOWORD(v)) > 5) return f;
    for (i = 0; i < 4; i++) { for (k = 0; k < 3 && (f[n - 3 + k] | 32) == X[i][k]; k++) ; if (k == 3) return rexsh_orig_w(f, b); }
    return f;
}
int rexsh_was(LPCWSTR f, WIN32_FIND_DATAW *o)                    /* 1: its original's entry (shimapi386.c asks too) */
{
    WCHAR b[MAX_PATH * 2]; const WCHAR *q = exe11(f, b); HANDLE h; DWORD e;
    if (q == f) return 0;
    e = GetLastError(); h = FindFirstFileW(q, o); SetLastError(e);
    if (h == INVALID_HANDLE_VALUE) return 0;
    FindClose(h); return 1;
}
/* The same for a file that is only read: Steam compares the checksums of its programs, others their signature, and stat() of
 * Microsoft's C runtime opens the file from Visual C++ 2015 on.  On 2000 and XP nothing else of REXSHIM's CreateFile
 * (shimapi26.c) is wanted. */
HANDLE WINAPI rex_CreateFileW(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE); HANDLE WINAPI rex_CreateFileA(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
#define ASKS11(acc, disp, fl) (!((acc) & ~(GENERIC_READ | FILE_READ_DATA | FILE_READ_ATTRIBUTES | FILE_READ_EA | READ_CONTROL | SYNCHRONIZE)) && (disp) == OPEN_EXISTING && !((fl) & FILE_FLAG_DELETE_ON_CLOSE))
static int nt5_11(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 5; }
#undef CreateFileW       /* (the system's own here, not rex_CreateFileW: shimhost.h) */
#undef CreateFileA
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static HANDLE dev11(HANDLE h, LPCWSTR f, LPCSTR fa, DWORD acc)            /* a device's name goes into the trace, with the handle or the refusal */
{
    char t[80]; int i; DWORD e;
    if (f ? f[0] != '\\' || f[1] != '\\' || f[2] != '.' : !fa || fa[0] != '\\' || fa[1] != '\\' || fa[2] != '.') return h;
    e = GetLastError();
    for (i = 0; i < 79 && (f ? f[i] : fa[i]); i++) t[i] = (char)(f ? f[i] < 128 ? f[i] : '?' : fa[i]);
    t[i] = 0; rexsh_trace("device opened", t, (DWORD)(ULONG_PTR)h, acc); SetLastError(e);
    return h;
}
/* written anew on 2000 and XP: Windows' own files stay (shimapi460.c; on the others shimapi26.c and shimapi451.c ask) */
int rexsh_osf_new_w(const WCHAR *f, WCHAR *to); int rexsh_osf_new_a(const char *f, char *to); int rexsh_osf_gone_w(const WCHAR *f); int rexsh_osf_gone_a(const char *f);
void rexsh_osf_opened_w(HANDLE h, const WCHAR *f, const WCHAR *prg); void rexsh_osf_opened_a(HANDLE h, const char *f, const char *prg);
#define ANEW11(disp, acc, gone) (((disp) == CREATE_ALWAYS || (disp) == TRUNCATE_EXISTING || ((disp) != OPEN_EXISTING && gone(f))) && ((acc) & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA)))
HANDLE rexsh_line_w(LPCWSTR n, DWORD acc, DWORD disp, DWORD fl);
REXAPI HANDLE WINAPI rexd_CreateFileW(LPCWSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE t)
{
    WCHAR b[MAX_PATH * 2]; HANDLE l;
    if ((l = rexsh_line_w(f, acc, disp, fl)) != NULL) return l;                /* shimapi461.c */
    if (ASKS11(acc, disp, fl)) f = exe11(f, b);
    else if (nt5_11() && ANEW11(disp, acc, rexsh_osf_gone_w) && rexsh_osf_new_w(f, b)) { HANDLE h = CreateFileW(b, acc, share, sa, CREATE_ALWAYS, fl, t); rexsh_osf_opened_w(h, f, b); if (h != INVALID_HANDLE_VALUE) SetLastError(disp == CREATE_ALWAYS ? ERROR_ALREADY_EXISTS : 0); return h; }
    return dev11(nt5_11() ? CreateFileW(f, acc, share, sa, disp, fl, t) : rex_CreateFileW(f, acc, share, sa, disp, fl, t), f, NULL, acc);
}
REXAPI HANDLE WINAPI rexd_CreateFileA(LPCSTR f, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE t)
{
    WCHAR w[MAX_PATH], b[MAX_PATH * 2]; const WCHAR *q;
    if (ASKS11(acc, disp, fl) && is_nt11() && f && MultiByteToWideChar(CP_ACP, 0, f, -1, w, MAX_PATH) && (q = exe11(w, b)) != w) return CreateFileW(q, acc, share, sa, disp, fl, t);
    if (nt5_11() && ANEW11(disp, acc, rexsh_osf_gone_a)) { char o[MAX_PATH]; HANDLE h; if (rexsh_osf_new_a(f, o)) { h = CreateFileA(o, acc, share, sa, CREATE_ALWAYS, fl, t); rexsh_osf_opened_a(h, f, o); if (h != INVALID_HANDLE_VALUE) SetLastError(disp == CREATE_ALWAYS ? ERROR_ALREADY_EXISTS : 0); return h; } }
    return dev11(nt5_11() ? CreateFileA(f, acc, share, sa, disp, fl, t) : rex_CreateFileA(f, acc, share, sa, disp, fl, t), NULL, f, acc);
}
#define CreateFileW rex_CreateFileW
#define CreateFileA rex_CreateFileA
int rexsh_junc_w(const WCHAR *in, WCHAR *out, int cap, int self); int rexsh_junc_is(const WCHAR *in);
REXAPI BOOL WINAPI rex_GetFileAttributesExW(LPCWSTR f, int lvl, LPVOID info)
{
    typedef BOOL (WINAPI *PX)(LPCWSTR, int, LPVOID); PX x = is_nt11() ? (PX)p11("KERNEL32.DLL", "GetFileAttributesExW") : NULL;
    if (x) {
        WIN32_FIND_DATAW o; WIN32_FILE_ATTRIBUTE_DATA *a = (WIN32_FILE_ATTRIBUTE_DATA *)info; WCHAR j11[MAX_PATH * 2]; int link = rexsh_junc_is(f); BOOL r;
        if (rexsh_junc_w(f, j11, MAX_PATH * 2, 0)) f = j11;                                  /* NT 4.0: below a junction (shimjunc.c) */
        r = x(f, lvl, info); if (r && !lvl && link) a->dwFileAttributes |= 0x400;
        if (r && !lvl && rexsh_was(f, &o)) { a->nFileSizeHigh = o.nFileSizeHigh; a->nFileSizeLow = o.nFileSizeLow; a->ftLastWriteTime = o.ftLastWriteTime; }
        return r;
    }
    {
    WCHAR b11[MAX_PATH * 2], o11[MAX_PATH * 2]; WIN32_FIND_DATAW fd; HANDLE h; WIN32_FILE_ATTRIBUTE_DATA *d = (WIN32_FILE_ATTRIBUTE_DATA *)info;
    DWORD at; char a[MAX_PATH * 2];
    if (!is_nt11()) return rex_GetFileAttributesExA(pa11(f, a, sizeof a), lvl, info);
    if (lvl != 0 || !f || !info) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    at = GetFileAttributesW(f);
    if (at == 0xFFFFFFFF) return FALSE;
    memset(d, 0, sizeof *d);
    d->dwFileAttributes = at;
    h = FindFirstFileW(at & FILE_ATTRIBUTE_DIRECTORY ? f : orig11(f, b11, o11), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        FindClose(h);
        d->ftCreationTime = fd.ftCreationTime; d->ftLastAccessTime = fd.ftLastAccessTime;
        d->ftLastWriteTime = fd.ftLastWriteTime;
        d->nFileSizeHigh = fd.nFileSizeHigh; d->nFileSizeLow = fd.nFileSizeLow;
    }
    return TRUE;
    }
}

/* FindExInfoBasic (no short names) and FIND_FIRST_EX_LARGE_FETCH are of Windows 7: the systems from NT 4.0 on that have the
 * function refuse them (ERROR_INVALID_PARAMETER), and the folder looks empty.  Both only save time: without them the same
 * is found.  (Measured on XP: Steam unpacked its update, "installed" no file of it, and loaded it again, for ever.) */
void rexsh_find_begun_w(HANDLE h, LPCWSTR f, WIN32_FIND_DATAW *d);          /* shimapi386.c: the list shows prepared programs as they were */
void rexsh_find_flags(int *lvl, DWORD *fl)
{
    DWORD v = GetVersion();
    if (LOBYTE(LOWORD(v)) > 6 || (LOBYTE(LOWORD(v)) == 6 && HIBYTE(LOWORD(v)) >= 1)) return;
    if (*lvl == 1) *lvl = 0;
    *fl &= ~2UL;
}
REXAPI HANDLE WINAPI rex_FindFirstFileExW(LPCWSTR p, int lvl, LPVOID fd, int op, LPVOID filt, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(LPCWSTR, LPWIN32_FIND_DATAW); typedef HANDLE (WINAPI *PX)(LPCWSTR, int, LPVOID, int, LPVOID, DWORD);
    P u; PX x = is_nt11() ? (PX)p11("KERNEL32.DLL", "FindFirstFileExW") : NULL;
    if (x) {
        HANDLE h;
        rexsh_find_flags(&lvl, &fl); h = x(p, lvl, fd, op, filt, fl); rexsh_find_begun_w(h, p, (WIN32_FIND_DATAW *)fd);
        return h;
    }
    (void)lvl; (void)op; (void)filt; (void)fl;
    if (is_nt11()) return FindFirstFileW(p, (LPWIN32_FIND_DATAW)fd);
    u = (P)p11("REXUNI.DLL", "FindFirstFileW");
    if (!u) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return INVALID_HANDLE_VALUE; }
    return u(p, (LPWIN32_FIND_DATAW)fd);
}

/* VirtualAllocEx, VirtualFreeEx: shimapi232.c */
REXAPI DWORD WINAPI rex_SetCriticalSectionSpinCount(LPCRITICAL_SECTION c, DWORD n) { (void)c; (void)n; return 0; }
/* SetThreadIdealProcessor: shimapi205.c */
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
/* Later systems know some statuses that are no NT ones: an RPC status or a
 * Windows error in the clothes of one (C001xxxx, 8007xxxx, C007xxxx: the low
 * half is the error), a D for a C, and the program's own (bit 29), which stay
 * as they are.  libuv keeps the error of a read that fails at once as C007xxxx
 * and got 317 for it on NT 3.1: "read UNKNOWN" where the output of a child
 * process had ended (src/test/uvread.c). */
REXAPI ULONG WINAPI rex_RtlNtStatusToDosError(LONG s)
{
    static const struct { LONG st; ULONG e; } m[] = {
        { 0, 0 }, { (LONG)0xC0000005L, ERROR_NOACCESS }, { (LONG)0xC0000008L, ERROR_INVALID_HANDLE },
        { (LONG)0xC000000DL, ERROR_INVALID_PARAMETER }, { (LONG)0xC0000017L, ERROR_NOT_ENOUGH_MEMORY },
        { (LONG)0xC0000022L, ERROR_ACCESS_DENIED }, { (LONG)0xC0000023L, ERROR_INSUFFICIENT_BUFFER },
        { (LONG)0xC0000034L, ERROR_FILE_NOT_FOUND }, { (LONG)0xC000003AL, ERROR_PATH_NOT_FOUND },
        { (LONG)0xC0000035L, ERROR_ALREADY_EXISTS }, { (LONG)0xC0000002L, ERROR_INVALID_FUNCTION },
        { (LONG)0xC00000BBL, ERROR_NOT_SUPPORTED }, { (LONG)0x00000102L, WAIT_TIMEOUT },
        { (LONG)0x80000005L, ERROR_MORE_DATA }, { (LONG)0xC0000004L, ERROR_BAD_LENGTH },
        /* (Windows 95 has no such function in its NTDLL) */
        { (LONG)0xC0000011UL, 38 }, { (LONG)0xC0000001UL, 31 }, { (LONG)0xC0000010UL, 1 }, { (LONG)0xC0000013UL, 21 }, { (LONG)0xC0000018UL, 487 }, { (LONG)0xC0000024UL, 6 },
        { (LONG)0xC0000033UL, 123 }, { (LONG)0xC0000043UL, 32 }, { (LONG)0xC0000054UL, 33 }, { (LONG)0xC0000056UL, 5 }, { (LONG)0xC0000061UL, 1314 }, { (LONG)0xC0000078UL, 1337 },
        { (LONG)0xC000007CUL, 1008 }, { (LONG)0xC000007FUL, 112 }, { (LONG)0xC000009AUL, 1450 }, { (LONG)0xC00000A2UL, 19 }, { (LONG)0xC00000B0UL, 233 }, { (LONG)0xC00000B1UL, 232 },
        { (LONG)0xC00000B5UL, 121 }, { (LONG)0xC00000BAUL, 5 }, { (LONG)0xC00000FDUL, 1001 }, { (LONG)0xC0000101UL, 145 }, { (LONG)0xC0000103UL, 267 }, { (LONG)0xC0000120UL, 995 },
        { (LONG)0xC0000128UL, 6 }, { (LONG)0xC000012DUL, 1455 }, { (LONG)0xC0000135UL, 126 }, { (LONG)0xC0000139UL, 127 }, { (LONG)0xC000014BUL, 109 }, { (LONG)0xC0000225UL, 1168 },
        { (LONG)0x80000006UL, 18 }, { (LONG)0x8000001AUL, 259 }, { (LONG)0x00000103UL, 997 } };
    typedef ULONG (WINAPI *P)(LONG);
    P h = (P)host11("NTDLL.DLL", "RtlNtStatusToDosError");
    int i;
    if (s & 0x20000000L) return (ULONG)s;
    if (((ULONG)s & 0xF0000000UL) == 0xD0000000UL) s = (LONG)((ULONG)s & ~0x10000000UL);
    if (HIWORD(s) == 0xC001 || HIWORD(s) == 0x8007 || HIWORD(s) == 0xC007) return LOWORD(s);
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
REXAPI void WINAPI rex_PathStripPathW(LPWSTR p)
{
    LPWSTR f = rex_PathFindFileNameW(p);
    if (f && f != p) memmove(p, f, (wl11(f) + 1) * sizeof(WCHAR));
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
   /* nothing to substitute: callers keep the path */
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
/* What OLE keeps in the thread block since Windows NT 4.0 (TEB+F80h,
 * ReservedForOle; at +0Ch the flags): programs read there which apartment a
 * thread is in, without a call - Chrome 159 does (base::win::
 * GetComApartmentTypeForThread) and ends itself where its own thread has none.
 * REX's OLE32 for Windows NT 3.1 (ReactOS's) has the structure and leaves the
 * flags at 0.  They are taken from its own record of the thread: the apartment
 * at +0, and in that at +0Ch whether it is the one of many threads. */
#ifndef _WIN64
extern DWORD teb11(void);
#pragma aux teb11 = "mov eax,fs:[18h]" value [eax] modify exact [eax];
static void apt_flags11(DWORD m)
{
    DWORD *t, *ap, v = GetVersion();
    if ((v & 0x80000000UL) || (LOWORD(v) != 0x0A03 && (LOBYTE(LOWORD(v)) != 3 || !GetModuleHandleA("RXOLE32.DLL")))) return;            /* NT 3.1, or REX's OLE32 on 3.5x: nobody but this OLE32 writes there */
    if ((t = *(DWORD **)(teb11() + 0xF80)) == NULL) return;
    ap = (DWORD *)t[0];
    t[3] = (t[3] & ~0x1C0UL) | (!ap ? 0 : ap[3] ? 0x140 /* multithreaded; no OLE 1 */ : 0x80 | ((m & 4) ? 0x40 : t[3] & 0x40) /* COINIT_DISABLE_OLE1DDE */);
}
#else
#define apt_flags11(m) ((void)0)
#endif
/* the OLE32 the program has: RetroExtender's copy beside the system's, the one
 * that is loaded, or the one that would be - REXCORE knows the runtime DLLs */
static FARPROC ole11(const char *fn)
{
    typedef HMODULE (WINAPI *ND)(LPCSTR); HMODULE m = GetModuleHandleA("RXOLE32.DLL"), c; ND nd;
    if (m) return GetProcAddress(m, fn);
    if (!GetModuleHandleA("OLE32.DLL") && (c = GetModuleHandleA("REXCORE.DLL")) != NULL && (nd = (ND)GetProcAddress(c, "RexNeedDll")) != NULL && (m = nd("OLE32.DLL")) != NULL) return GetProcAddress(m, fn);
    return host11("OLE32.DLL", fn);
}
/* threads in the multithreaded apartment: while there is one, every thread without an apartment of its own belongs to it */
static LONG g_mta11;
int rexsh_apt_mta(void) { return g_mta11 > 0; }
/* a thread ends without CoUninitialize: OLE32 takes it out of its apartment by itself */
void rexsh_apt_thread_end(void)
{
    DWORD t = apt_slot(); ULONG_PTR v = t == 0xFFFFFFFF ? 0 : (ULONG_PTR)TlsGetValue(t);
    if (v >> 2) { if ((v & 3) == 2) InterlockedDecrement(&g_mta11); TlsSetValue(t, NULL); }
}
static void apt_count11(int by, ULONG_PTR want)
{
    DWORD t = apt_slot(); ULONG_PTR v = t == 0xFFFFFFFF ? 0 : (ULONG_PTR)TlsGetValue(t), n;
    if (t == 0xFFFFFFFF || (by < 0 && !(v >> 2))) return;
    n = (v >> 2) + by;
    if (!(v >> 2) && by > 0 && want == 2) InterlockedIncrement(&g_mta11); else if (!n && (v & 3) == 2) InterlockedDecrement(&g_mta11);
    TlsSetValue(t, n ? (LPVOID)((n << 2) | (by > 0 ? want : v & 3)) : NULL);
}
REXAPI HRESULT WINAPI rex_CoInitializeEx(LPVOID r, DWORD m)
{
    typedef HRESULT (WINAPI *P)(LPVOID); typedef HRESULT (WINAPI *PX)(LPVOID, DWORD);
    PX x = (PX)ole11("CoInitializeEx");
    P h = x ? NULL : (P)ole11("CoInitialize");
    DWORD t = apt_slot();
    ULONG_PTR v = t == 0xFFFFFFFF ? 0 : (ULONG_PTR)TlsGetValue(t);
    ULONG_PTR want = (m & 2) ? 1 : 2;              /* COINIT_APARTMENTTHREADED */
    HRESULT hr = S_OK;
    if (x) {                                       /* an OLE32 that knows apartments decides */
        hr = x(r, m);
        if (SUCCEEDED(hr)) { apt_count11(1, want); apt_flags11(m); }
        return hr;
    }
    if (v >> 2) {
        if ((v & 3) != want) return (HRESULT)0x80010106L;   /* RPC_E_CHANGED_MODE */
        if (h) h(r);                               /* keeps the host's count balanced */
        hr = S_FALSE;
    } else if (h) {
        hr = h(r);
        if (FAILED(hr)) return hr;
        hr = S_OK;
    }
    apt_count11(1, want);
    return hr;
}
REXAPI HRESULT WINAPI rex_CoInitialize(LPVOID r) { return rex_CoInitializeEx(r, 2); }
REXAPI void WINAPI rex_CoUninitialize(void)
{
    typedef void (WINAPI *P)(void);
    P h = (P)ole11("CoUninitialize");
    apt_count11(-1, 0);
    if (h) { h(); apt_flags11(0); }
}
REXAPI HRESULT WINAPI rex_OleInitialize(LPVOID r)
{
    typedef HRESULT (WINAPI *P)(LPVOID);
    P h = (P)ole11("OleInitialize");
    HRESULT hr = h ? h(r) : S_OK;
    if (h && SUCCEEDED(hr)) { apt_count11(1, 1); apt_flags11(4); }
    return hr;
}
REXAPI void WINAPI rex_OleUninitialize(void)
{
    typedef void (WINAPI *P)(void);
    P h = (P)ole11("OleUninitialize");
    if (h) { h(); apt_count11(-1, 0); apt_flags11(0); }
}
HRESULT WINAPI rex_RexCoCreateInstance(const GUID *clsid, const GUID *iid, void **out);   /* shimapi16.c */
HRESULT rexsh_com_create(const GUID *c, void *outer, DWORD ctx, const GUID *iid, void **out);   /* shimapi49.c */
int rexsh_com_here(const GUID *c); int rexsh_com_none(const GUID *c, void *outer, DWORD ctx, const GUID *iid, void **out, HRESULT *hr);
void rexsh_ole_whose(void);                                              /* shimlook.c */
void rexsh_link_watch(const GUID *clsid, void *obj);                     /* shimapi51.c */
REXAPI HRESULT WINAPI rex_CoCreateInstance(REFCLSID c, LPUNKNOWN o, DWORD x, REFIID i, LPVOID *pv)
{
    typedef HRESULT (WINAPI *P)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID *);
    P h = (rexsh_ole_whose(), (P)host11("OLE32.DLL", "CoCreateInstance"));
    /* no OLE32 (NT 3.1): registered in-process servers through shimapi49.c */
    HRESULT hr;
    if (h && pv && (x & 1) && rexsh_com_here((const GUID *)c)) {                                             /* Windows NT 3.5x: made in this thread (shimapi49.c, own49) */
        hr = rexsh_com_create((const GUID *)c, o, x, (const GUID *)i, pv);
        if (hr >= 0) return hr;
    }
    if (!h || !pv || !rexsh_com_none((const GUID *)c, o, x, (const GUID *)i, pv, &hr))                       /* (3.5x: a class that is not there, none49) */
    hr = h ? h(c, o, x, i, pv) : rexsh_com_create((const GUID *)c, o, x, (const GUID *)i, pv);
    if (hr == (HRESULT)0x80070057L && h && (x & ~0xFUL) && (x & 0xFUL)) hr = h(c, o, x & 0xFUL, i, pv);      /* OLE32 before DCOM: no CLSCTX_REMOTE_SERVER (rexcore.c, rexc_CoCreateInstance) */
    if (hr >= 0 && pv) rexsh_link_watch((const GUID *)c, *pv);
    /* classes of newer Windows versions REXSHIM implements itself (shimapi16.c) */
    if (hr < 0 && !o && pv) {
        HRESULT h2 = rex_RexCoCreateInstance((const GUID *)c, (const GUID *)i, pv);
        if (h2 >= 0) return h2;
        *pv = NULL;
        if (hr == (HRESULT)0x80040154L) return h2;               /* the class is REXSHIM's: its answer (E_NOINTERFACE ...) */
    }
    return hr;
}
REXAPI HRESULT WINAPI rex_CoCreateGuid(GUID *g)
{
    typedef HRESULT (WINAPI *P)(GUID *);
    P h = (P)host11("OLE32.DLL", "CoCreateGuid");
    typedef LONG (WINAPI *PB)(PVOID, PUCHAR, ULONG, ULONG);
    PB rnd = (PB)rex_BCryptGenRandom;                            /* not by name: shimhost.h hides REXSHIM's own functions */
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
    else if (vt == 8) rex_SysFreeString(*(BSTR *)((BYTE *)pv + 8));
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

REXAPI int WINAPI rex_WSCGetProviderPath(LPGUID id, LPWSTR p, LPINT n, LPINT err)
{ (void)id; (void)p; (void)n; if (err) *err = 10022; return -1; }

/* ======================================================================== */
/*  msimg32 / userenv                                                        */
/* ======================================================================== */
typedef struct { LONG x, y; USHORT r, g, b, a; } RX_TRIV;
static BOOL grad_tri11(HDC dc, const RX_TRIV *v, ULONG nv, const ULONG *mesh, ULONG nm);
static BOOL WINAPI impl11_GradientFill(HDC dc, RX_TRIV *v, ULONG nv, PVOID mesh, ULONG nm, ULONG mode)
{
    typedef BOOL (WINAPI *P)(HDC, RX_TRIV *, ULONG, PVOID, ULONG, ULONG);
    P h = (P)host11("MSIMG32.DLL", "GradientFill");
    ULONG i;
    if (h) return h(dc, v, nv, mesh, nm, mode);
    if (mode == 2) return grad_tri11(dc, v, nv, (const ULONG *)mesh, nm);
    if (mode > 2) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    for (i = 0; i < nm; i++) {
        ULONG *r = (ULONG *)mesh + 2 * i; RX_TRIV *a = &v[r[0]], *b = &v[r[1]];
        LONG span = mode ? b->y - a->y : b->x - a->x, k, step = 1, x0, x1, y0, y1;
        /* two opposite corners, in any order (the edges of Visual C# 2008's document area were not painted) */
        if (span < 0) { RX_TRIV *t = a; a = b; b = t; span = -span; }
        x0 = a->x < b->x ? a->x : b->x; x1 = a->x < b->x ? b->x : a->x; y0 = a->y < b->y ? a->y : b->y; y1 = a->y < b->y ? b->y : a->y;
        if (span > 256) step = span / 256;
        for (k = 0; k < span; k += step) {
            RECT rc; HBRUSH br;
            int R = (a->r + (int)((LONG)(b->r - a->r) * k / span)) >> 8;
            int G = (a->g + (int)((LONG)(b->g - a->g) * k / span)) >> 8;
            int B = (a->b + (int)((LONG)(b->b - a->b) * k / span)) >> 8;
            LONG e = k + step < span ? k + step : span;
            if (mode) SetRect(&rc, x0, y0 + k, x1, y0 + e);
            else SetRect(&rc, x0 + k, y0, x0 + e, y1);
            br = CreateSolidBrush(RGB(R, G, B));
            FillRect(dc, &rc, br);
            DeleteObject(br);
        }
    }
    return TRUE;
}
void *rexsh_dib_pre(HDC dc); void rexsh_dib_post(void *d);          /* shimapi17.c */
int rexsh_dib_emul(void);
int rexsh_dib_direct(HDC dc, RECT *c, BYTE **bits, int *h, DWORD *stride, int *topdown);
/* gradients across (mode 0) and down (1) on a 32-bit section of REXSHIM's: each pixel in its colour.  0 = not done */
static int grad_section11(HDC dc, const RX_TRIV *v, ULONG nv, const ULONG *mesh, ULONG nm, ULONG mode)
{
    RECT c, r; BYTE *bits; int H, td, x, y; DWORD st; ULONG i;
    if (mode > 1 || !v || !mesh || !rexsh_dib_emul() || !rexsh_dib_direct(dc, &c, &bits, &H, &st, &td)) return 0;
    for (i = 0; i < nm; i++) {
        const RX_TRIV *a, *b; LONG span, k0;
        if (mesh[2 * i] >= nv || mesh[2 * i + 1] >= nv) return 0;
        a = v + mesh[2 * i]; b = v + mesh[2 * i + 1];
        if (mode ? a->y > b->y : a->x > b->x) { const RX_TRIV *t = a; a = b; b = t; }
        r.left = a->x < b->x ? a->x : b->x; r.right = a->x < b->x ? b->x : a->x; r.top = a->y < b->y ? a->y : b->y; r.bottom = a->y < b->y ? b->y : a->y;
        span = mode ? r.bottom - r.top : r.right - r.left; k0 = mode ? r.top : r.left;
        if (!IntersectRect(&r, &r, &c)) continue;
#define MIX11(f, k) (((DWORD)(((double)a->f * (span - (k)) + (double)b->f * (k)) / span) >> 8) & 255)
#define COL11(k) (MIX11(r, k) << 16 | MIX11(g, k) << 8 | MIX11(b, k))
#define ROW11(y) ((DWORD *)(bits + (long)st * (td ? (y) : H - 1 - (y))))
        if (mode) for (y = r.top; y < r.bottom; y++) { DWORD *o = ROW11(y), q = COL11(y - k0); for (x = r.left; x < r.right; x++) o[x] = q; }
        else {
            DWORD *o = ROW11(r.top);
            for (x = r.left; x < r.right; x++) o[x] = COL11(x - k0);
            for (y = r.top + 1; y < r.bottom; y++) memcpy(ROW11(y) + r.left, o + r.left, (size_t)(r.right - r.left) * 4);
        }
    }
    return 1;
}
int rexsh_dib_rows(HDC dc, int x, int y, int w, int h, DWORD *px, int put);
int rexsh_few_dc(HDC dc);
int WINAPI rex_SetDIBitsToDevice(HDC dc, int xd, int yd, DWORD w, DWORD h, int xs, int ys, UINT start, UINT lines, const void *bits, const BITMAPINFO *bi, UINT use);
/* the same where the clip region is more than a rectangle, or on a window of a
 * display of few colours: as pictures of 32 bits, 64 rows at a time.  With one
 * brush for each shade GDI mixed every one of them of dark grey, blue and cyan
 * dots (Office 2007's large tooltips have round corners: grey writing on dots). */
static int grad_rows11(HDC dc, const RX_TRIV *v, ULONG nv, const ULONG *mesh, ULONG nm, ULONG mode)
{
    ULONG i; DWORD *px; BITMAPINFO bi; int drawn = 0, win = 0;
    if (mode > 1 || !v || !mesh || !rexsh_dib_emul() || GetMapMode(dc) != MM_TEXT) return 0;
    if (GetObjectType(dc) == OBJ_DC) { if (!rexsh_few_dc(dc)) return 0; win = 1; }
    for (i = 0; i < nm; i++) {
        const RX_TRIV *a, *b; LONG span, k0; RECT r, c; int x, y, w, h, n;
        if (mesh[2 * i] >= nv || mesh[2 * i + 1] >= nv) return drawn;
        a = v + mesh[2 * i]; b = v + mesh[2 * i + 1];
        if (mode ? a->y > b->y : a->x > b->x) { const RX_TRIV *t = a; a = b; b = t; }
        r.left = a->x < b->x ? a->x : b->x; r.right = a->x < b->x ? b->x : a->x; r.top = a->y < b->y ? a->y : b->y; r.bottom = a->y < b->y ? b->y : a->y;
        span = mode ? r.bottom - r.top : r.right - r.left; k0 = mode ? r.top : r.left;
        if (GetClipBox(dc, &c) == ERROR || !IntersectRect(&r, &r, &c)) continue;
        w = r.right - r.left;
        px = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)w * 64 * 4);
        if (!px) return drawn;
        for (y = r.top; y < r.bottom; y += h) {
            h = r.bottom - y; if (h > 64) h = 64;
            for (n = 0; n < h; n++) {
                DWORD *o = px + (long)n * w;
                if (mode) { DWORD q = COL11(y + n - k0); for (x = 0; x < w; x++) o[x] = q; }
                else if (n) memcpy(o, px, (size_t)w * 4);
                else for (x = 0; x < w; x++) o[x] = COL11(r.left + x - k0);
            }
            if (!win && !rexsh_dib_rows(dc, r.left, y, w, h, px, 1)) { HeapFree(GetProcessHeap(), 0, px); return drawn; }
            if (win) {
                memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
                rex_SetDIBitsToDevice(dc, r.left, y, (DWORD)w, (DWORD)h, 0, 0, 0, (UINT)h, px, &bi, DIB_RGB_COLORS);
            }
            drawn = 1;
        }
        HeapFree(GetProcessHeap(), 0, px);
    }
    return 1;
}
/* triangles (GRADIENT_FILL_TRIANGLE): three corners with a colour each, one row of pixels after the other; a pixel
 * belongs to it when its place lies right of the left edge and left of the right one, the lowest row does not */
static BOOL grad_tri11(HDC dc, const RX_TRIV *v, ULONG nv, const ULONG *mesh, ULONG nm)
{
    ULONG i; BITMAPINFO bi; RECT c;
    if (!v || !mesh) return FALSE;
    for (i = 0; i < 3 * nm; i++) if (mesh[i] >= nv) return FALSE;
    if (GetClipBox(dc, &c) == ERROR) return FALSE;
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biHeight = 1; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    for (i = 0; i < nm; i++) {
        const RX_TRIV *p[3], *t; LONG y, x, y0, y1; double det, dx, dy; int k; DWORD *px; LONG lo, hi;
        for (k = 0; k < 3; k++) p[k] = v + mesh[3 * i + k];
        if (p[0]->y > p[1]->y) { t = p[0]; p[0] = p[1]; p[1] = t; }
        if (p[1]->y > p[2]->y) { t = p[1]; p[1] = p[2]; p[2] = t; }
        if (p[0]->y > p[1]->y) { t = p[0]; p[0] = p[1]; p[1] = t; }
        det = (double)(p[1]->x - p[0]->x) * (p[2]->y - p[0]->y) - (double)(p[2]->x - p[0]->x) * (p[1]->y - p[0]->y);
        if (det == 0) continue;
        lo = hi = p[0]->x; for (k = 1; k < 3; k++) { if (p[k]->x < lo) lo = p[k]->x; if (p[k]->x > hi) hi = p[k]->x; }
        px = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(hi - lo + 1) * 4); if (!px) return FALSE;
        y0 = p[0]->y > c.top ? p[0]->y : c.top; y1 = p[2]->y < c.bottom ? p[2]->y : c.bottom;
        for (y = y0; y < y1; y++) {
            double l = p[0]->x + (double)(p[2]->x - p[0]->x) * (y - p[0]->y) / (p[2]->y - p[0]->y), r; LONG a, b;
            if (y < p[1]->y) r = p[0]->x + (double)(p[1]->x - p[0]->x) * (y - p[0]->y) / (p[1]->y - p[0]->y);
            else r = p[2]->y == p[1]->y ? p[1]->x : p[1]->x + (double)(p[2]->x - p[1]->x) * (y - p[1]->y) / (p[2]->y - p[1]->y);
            if (l > r) { double q = l; l = r; r = q; }
            a = (LONG)l; if (a < l) a++; b = (LONG)r; if (b < r) b++;                 /* (rounded up: from a to before b) */
            if (a < c.left) a = c.left; if (b > c.right) b = c.right;
            if (a >= b) continue;
            for (x = a; x < b; x++) {
                double w1, w2, w0; int R, G, B; dx = x - p[0]->x; dy = y - p[0]->y;
                w1 = (dx * (p[2]->y - p[0]->y) - dy * (p[2]->x - p[0]->x)) / det; w2 = (dy * (p[1]->x - p[0]->x) - dx * (p[1]->y - p[0]->y)) / det; w0 = 1 - w1 - w2;
#define TRI11(f, o) o = (int)(p[0]->f * w0 + p[1]->f * w1 + p[2]->f * w2) >> 8; if (o < 0) o = 0; if (o > 255) o = 255
                TRI11(r, R); TRI11(g, G); TRI11(b, B);
                px[x - a] = (DWORD)R << 16 | (DWORD)G << 8 | (DWORD)B;
            }
            bi.bmiHeader.biWidth = b - a;
            rex_SetDIBitsToDevice(dc, a, y, (DWORD)(b - a), 1, 0, 0, 0, 1, px, &bi, DIB_RGB_COLORS);
        }
        HeapFree(GetProcessHeap(), 0, px);
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_GradientFill(HDC dc, RX_TRIV *v, ULONG nv, PVOID mesh, ULONG nm, ULONG mode)
{
    void *p17; BOOL r17;
    GTR("GradientFill", dc, NULL, 6, dc);
    if (grad_section11(dc, v, nv, (const ULONG *)mesh, nm, mode)) return TRUE;
    if (grad_rows11(dc, v, nv, (const ULONG *)mesh, nm, mode)) return TRUE;
    p17 = rexsh_dib_pre(dc);
    r17 = impl11_GradientFill(dc, v, nv, mesh, nm, mode);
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
static struct { HBRUSH b; COLORREF c; } g_sb11[32];
REXAPI HBRUSH WINAPI rex_GetSysColorBrush(int i)
{
    COLORREF c;
    if (i < 0 || i >= 31) return NULL;
    c = rex_GetSysColor(i);                                          /* colours the host lacks included */
    if (!g_sb11[i].b || g_sb11[i].c != c) { g_sb11[i].b = CreateSolidBrush(c); g_sb11[i].c = c; }      /* (after a change of colours: another one; the old may be in use) */
    return g_sb11[i].b;
}
int rexsh_sysbrush_is(HGDIOBJ o) { int i; for (i = 0; i < 31; i++) if (o == (HGDIOBJ)g_sb11[i].b) return o != NULL; return 0; }      /* (shimapi81.c) */
/* LoadImageW: shimapi41.c */
int rexsh_no_msgonly(void); HWND rexsh_find_msgwnd(HWND after, LPCSTR cls, LPCSTR title, LPCWSTR clsw, LPCWSTR titlew, int wide);     /* shimapi142.c */
HWND WINAPI rex_FindWindowExA(HWND, HWND, LPCSTR, LPCSTR);
REXAPI HWND WINAPI rex_FindWindowExW(HWND p, HWND after, LPCWSTR cls, LPCWSTR title)
{
    /* NT 3.1: top-level search only (child windows by enumeration) */
    char c[256], t[512]; HWND h; typedef HWND (WINAPI *P)(HWND, HWND, LPCWSTR, LPCWSTR); P f;
    LPCSTR cn = ((ULONG_PTR)cls >> 16) ? wa11(cls, c, sizeof c) : (LPCSTR)cls;
    LPCSTR tn = title ? wa11(title, t, sizeof t) : NULL;
    if (GetVersion() & 0x80000000UL) return rex_FindWindowExA(p, after, cn, tn);
    if (p == (HWND)(LONG_PTR)-3 && rexsh_no_msgonly()) return rexsh_find_msgwnd(after, NULL, NULL, cls, title, 1);
    if ((f = (P)rexl_proc("USER32.DLL", "FindWindowExW")) != NULL) return f(p, after, cls, title);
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
    {   int n = lstrlenA(f); while (n > 0 && f[n - 1] == ' ') f[--n] = 0; }           /* (Windows leaves them out; F#'s compiler asks for "...\\cvtres.exe " and waits for its process) */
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
        char x[5]; int k = n > 5 && f[n - 1] == '"' ? n - 5 : n - 4;
        x[0] = 0; if (k > 0) { memcpy(x, f + k, 4); x[4] = 0; }
        if (!lstrcmpiA(x, ".exe") || !lstrcmpiA(x, ".com") || !lstrcmpiA(x, ".bat") || (!lstrcmpiA(x, ".cmd") && !(GetVersion() & 0x80000000UL))) {
            char *cl = (char *)HeapAlloc(GetProcessHeap(), 0, MAX_PATH * 2 + 1100);
            STARTUPINFOA si; PROCESS_INFORMATION pi; BOOL ok;
            if (!cl) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
            wsprintfA(cl, f[0] == '"' || !strchr(f, ' ') ? "%s%s%s" : "\"%s\"%s%s", f, p[0] ? " " : "", p);      /* (NT 3.1 takes no quotation marks round the program) */
            memset(&si, 0, sizeof si); si.cb = sizeof si;
            si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = (WORD)e->nShow;
            ok = CreateProcessA(NULL, cl, NULL, NULL, FALSE, 0, NULL, d[0] ? d : NULL, &si, &pi);
            rexsh_trace("ShellExecuteEx: started with its handle", cl, (DWORD)ok, e->fMask);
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
    if ((INT_PTR)r <= 32) {      /* the error number of later systems for each answer of 16 bits (a set-up reported "code 0, NO_ERROR" for a .pdf without a reader) */
        static const WORD E[33] = { 8, 0, 2, 3, 0, 5, 0, 0, 8, 0, 0, 11, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 1155 /* ERROR_NO_ASSOCIATION */, 1156 /* ERROR_DDE_FAIL */, 1156, 1156, 1155, 1157 /* ERROR_DLL_NOT_FOUND */ };
        int k = (INT_PTR)r < 0 ? 0 : (int)(INT_PTR)r; if (E[k]) SetLastError(E[k]); else if (!GetLastError()) SetLastError(ERROR_BAD_FORMAT);
        rexsh_trace("ShellExecuteEx: not opened (answer, error)", f, (DWORD)k, GetLastError());
        return FALSE;
    }
    return TRUE;
}
/* SHGetSpecialFolderLocation, SHGetPathFromIDListW, SHGetFileInfoW, SHBrowseForFolderW: shimapi50.c */
/* SHFileOperationW: shimapi21.c */
/* SHChangeNotify: shimapi141.c */

/* CryptoAPI on systems without it: the hash provider of shimapi9.c
 * (CryptAcquireContextA, CryptReleaseContext, CryptCreateHash, CryptHashData,
 * CryptGetHashParam, CryptSetHashParam, CryptDestroyHash, CryptDuplicateHash).
 * It has no keys: */
REXAPI BOOL WINAPI rex_CryptGenRandom(ULONG_PTR h, DWORD n, BYTE *b)
{
    typedef LONG (WINAPI *PB)(PVOID, PUCHAR, ULONG, ULONG);
    PB rnd = (PB)rex_BCryptGenRandom;                            /* not by name: shimhost.h hides REXSHIM's own functions */
    (void)h;
    return rnd && rnd(NULL, b, n, 2) >= 0;
}
/* ImpersonateLoggedOnUser, DuplicateTokenEx: shimapi231.c */
/* SetSecurityInfo and the other access-control helpers: shimapi24.c */

/* An image list "of the display's depth": Lazarus asks GetDeviceCaps and makes
 * lists of 4 bits on a display of 16 colours, then adds pictures with an alpha
 * channel; what is clear in them came out black (PeaZip).  A program with the
 * manifest for common controls 6 gets one of 32 bits there, as on the displays
 * it was made for: COMCTL32 blends the pictures with what is behind them.
 * (NT 3.5's own COMCTL32 has no image lists: NULL without RXCOMCTL.)
 *
 * Flags of version 6 (ILC_MIRROR, ILC_PERITEMMIRROR, ILC_ORIGINALSIZE,
 * ILC_HIGHQUALITYSCALE) are wishes: a COMCTL32 before it makes no list at all
 * when it is asked for one of them (measured on 98; Rufus on Windows 2000 had
 * no picture on any button).  It is asked again without them.  Nor does it
 * blend the pictures of a 32-bit list, they stand on black: such a list gets
 * a mask there, and what is clear in an icon stays clear. */
int rexsh_cc5(void)                                          /* is the system's COMCTL32 older than version 6? */
{
    typedef HRESULT (WINAPI *V)(DWORD *); static int old = -1; DWORD d[5]; V v;
    if (old < 0) { d[0] = sizeof d; d[1] = 0; v = (V)host11("COMCTL32.DLL", "DllGetVersion"); old = !v || FAILED(v(d)) || d[1] < 6; }
    return old;
}
int rexsh_cc6(void);                                             /* shimapi74.c */
REXAPI PVOID WINAPI rex_ImageList_Create(int cx, int cy, UINT f, int n, int g)
{
    typedef PVOID (WINAPI *P)(int, int, UINT, int, int); P r = NULL; HMODULE m = GetModuleHandleA("RXCOMCTL.DLL"); UINT d = f & 0xFE; static int bits;
    if (m) r = (P)GetProcAddress(m, "ImageList_Create");
    if (!r) r = (P)host11("COMCTL32.DLL", "ImageList_Create");
    if (!bits) { HDC dc = GetDC(NULL); bits = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES); ReleaseDC(NULL, dc); }
    if (m && (d == 4 || d == 8) && (int)d == bits && rexsh_cc6()) f = (f & ~0xFEU) | 0x20;          /* ILC_COLOR32 */
    if (!m && (f & 0xFF) == 0x20 && rexsh_cc5() && rexsh_cc6()) f |= 1;                                /* ILC_MASK */
    if (r) { PVOID il = r(cx, cy, f, n, g); return il || !(f & ~0x8FFUL) ? il : r(cx, cy, f & 0x8FF, n, g); }
    return NULL;
}
/* ImageList_AddMasked, ImageList_Add: shimapi104.c */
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
typedef BOOL (CALLBACK *RX11_LOCW)(LPWSTR);
static RX11_LOCW g_l11; static CRITICAL_SECTION g_l11cs; static LONG g_l11i;
static BOOL CALLBACK l11_cb(LPSTR s) { WCHAR w[32]; aw11(s, w, 32); return g_l11(w); }
BOOL WINAPI rex_EnumSystemLocalesA(LOCALE_ENUMPROCA fn, DWORD fl);
REXAPI BOOL WINAPI rex_EnumSystemLocalesW(RX11_LOCW fn, DWORD f)
{
    BOOL r;
    if (!fn) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    rexl_cs_once(&g_l11i, &g_l11cs);
    EnterCriticalSection(&g_l11cs);
    g_l11 = fn;
    r = rex_EnumSystemLocalesA(l11_cb, f);                  /* shimapi19.c */
    LeaveCriticalSection(&g_l11cs);
    return r;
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
/* CreateProcessAsUserW: shimapi62.c */
