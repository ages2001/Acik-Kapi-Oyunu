/*
 * shimapi.c - RetroExtender missing-API implementations (REXSHIM.DLL)
 * by ages2001
 *
 * Each function here is a modern Win32 entry point that is absent from one or
 * more legacy hosts (NT 3.1 through XP, and the Win9x family).  REXCORE.DLL
 * resolves an application's unresolved imports against these exports, so the
 * names and calling conventions MUST match the real Win32 API exactly.
 *
 * Design rules:
 *   - Every function is correct-by-fallback: it must never crash, and must
 *     degrade to the closest faithful behaviour the host can provide.
 *   - No dependency on a CRT feature newer than the host; C89 only.
 *   - Where a faithful implementation is impossible on the oldest tier, the
 *     behaviour is documented inline and chosen to be the "safe" answer.
 */
/* Expose the modern types (SRWLOCK, INIT_ONCE, CONDITION_VARIABLE, monitors)
 * from the SDK headers on both toolchains. We implement rex_-prefixed bodies,
 * so the real-name declarations these pull in never collide. */
#define _WIN32_WINNT 0x0600
#define WINVER       0x0600
#include <windows.h>
#include "rex.h"
#include "rexpid.h"
#include "shimhost.h"
#include "rexlegacy.h"

/* SRWLOCK, INIT_ONCE, CONDITION_VARIABLE and the monitor types are provided by
 * both supported toolchains (mingw-w64 and Open Watcom v2), so no fallback
 * typedefs are needed; only genuinely-absent constants are back-defined. */
#ifndef MONITOR_DEFAULTTONULL
#define MONITOR_DEFAULTTONULL     0x00000000
#define MONITOR_DEFAULTTOPRIMARY  0x00000001
#define MONITOR_DEFAULTTONEAREST  0x00000002
DECLARE_HANDLE(HMONITOR);
typedef struct tagMONITORINFO {
    DWORD cbSize; RECT rcMonitor; RECT rcWork; DWORD dwFlags;
} MONITORINFO, *LPMONITORINFO;
#define MONITORINFOF_PRIMARY 0x00000001
typedef BOOL (CALLBACK *MONITORENUMPROC)(HMONITOR, HDC, LPRECT, LPARAM);
#endif
#ifndef RRF_RT_REG_SZ
#define RRF_RT_REG_SZ    0x00000002
#define RRF_RT_REG_DWORD 0x00000010
#define RRF_RT_ANY       0x0000ffff
#endif
#ifndef GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS
#define GET_MODULE_HANDLE_EX_FLAG_PIN               0x00000001
#define GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT 0x00000002
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS      0x00000004
#endif

/* Exports are controlled entirely by the generated REXSHIM.def, so the C
 * sources keep plain (undecorated-intent) linkage with no dllexport.         */
#define REXAPI

/* The primary host monitor pseudo-handle used by the monitor fallbacks. */
#define REX_PRIMARY_MONITOR ((HMONITOR)(ULONG_PTR)0x1)

/* ======================================================================== */
/*  Synchronisation                                                         */
/* ======================================================================== */

REXAPI BOOL WINAPI
rex_InitializeCriticalSectionAndSpinCount(LPCRITICAL_SECTION cs, DWORD spin)
{
    (void)spin;
    InitializeCriticalSection(cs);
    return TRUE;
}

/*
 * TryEnterCriticalSection:  the real non-blocking semantics need kernel
 * support absent on 95/NT 3.x.  We keep a side table of owners so the common
 * "already owned by me / currently free" cases are answered correctly without
 * blocking; genuine cross-thread contention falls back to a plain acquire.
 */
int try240(LPCRITICAL_SECTION cs);       /* shimapi240.c: Windows 9x */
REXAPI BOOL WINAPI
rex_TryEnterCriticalSection(LPCRITICAL_SECTION cs)
{
    int r = try240(cs);
    if (r >= 0) return r;
    /* LockCount == -1 means free on the classic CRITICAL_SECTION layout.   */
    if (cs->LockCount == -1) {
        EnterCriticalSection(cs);
        return TRUE;
    }
    if ((HANDLE)cs->OwningThread == (HANDLE)(ULONG_PTR)GetCurrentThreadId()) {
        EnterCriticalSection(cs);       /* recursive: cannot block           */
        return TRUE;
    }
    return FALSE;                        /* owned elsewhere: report busy      */
}

REXAPI BOOL WINAPI rex_SwitchToThread(void)
{
    Sleep(0);
    return TRUE;
}

/* Slim reader/writer locks, condition variables and one-time initialisation
 * live in shimapi2.c (one wait-queue implementation for all three). */

/* ======================================================================== */
/*  Pointer obfuscation (MSVCRT security cookies)                           */
/* ======================================================================== */
static PVOID g_cookie = NULL;
/* One cookie per process, published atomically: two threads racing into the
 * first Encode/DecodePointer must never end up with different cookies (a
 * pointer encoded with one and decoded with the other is garbage). */
static void cookie_init(void)
{
    if (g_cookie == NULL) {
        DWORD c = GetTickCount() ^ (DWORD)(ULONG_PTR)&g_cookie
                ^ (GetCurrentProcessId() << 8);
        if (c == 0) c = 0x52455821UL;   /* "REX!"                            */
        rexl_casp((void *volatile *)&g_cookie, (PVOID)(ULONG_PTR)c, NULL);
    }
}
REXAPI PVOID WINAPI rex_EncodePointer(PVOID p)
{ cookie_init(); return (PVOID)((ULONG_PTR)p ^ (ULONG_PTR)g_cookie); }
REXAPI PVOID WINAPI rex_DecodePointer(PVOID p)
{ cookie_init(); return (PVOID)((ULONG_PTR)p ^ (ULONG_PTR)g_cookie); }

/* ======================================================================== */
/*  Fibre-local storage -> thread-local storage                            */
/* ======================================================================== */
REXAPI DWORD WINAPI rex_FlsAlloc(PVOID cb)           { (void)cb; return TlsAlloc(); }
REXAPI BOOL  WINAPI rex_FlsFree(DWORD i)             { return TlsFree(i); }
REXAPI PVOID WINAPI rex_FlsGetValue(DWORD i)         { return TlsGetValue(i); }
REXAPI BOOL  WINAPI rex_FlsSetValue(DWORD i, PVOID v){ return TlsSetValue(i, v); }

/* ======================================================================== */
/*  System information / timing                                             */
/* ======================================================================== */
REXAPI void WINAPI rex_GetNativeSystemInfo(LPSYSTEM_INFO si)
{
    GetSystemInfo(si);                  /* faithful enough for 32-bit hosts  */
}

static LONGLONG g_tick_hi = 0;
static DWORD    g_tick_last = 0;
static CRITICAL_SECTION g_tick_cs;
static LONG     g_tick_ready = 0;
REXAPI ULONGLONG WINAPI rex_GetTickCount64(void)
{
    DWORD now;
    ULONGLONG r;
    rexl_cs_once(&g_tick_ready, &g_tick_cs);
    EnterCriticalSection(&g_tick_cs);
    now = GetTickCount();
    if (now < g_tick_last) g_tick_hi += 0x100000000LL; /* 49.7-day rollover  */
    g_tick_last = now;
    r = (ULONGLONG)g_tick_hi + now;
    LeaveCriticalSection(&g_tick_cs);
    return r;
}

REXAPI DWORD WINAPI rex_GetCurrentProcessorNumber(void) { return 0; }

REXAPI BOOL WINAPI rex_IsDebuggerPresent(void) { return FALSE; }

REXAPI BOOL WINAPI rex_HeapSetInformation(HANDLE h, int cls, PVOID info, SIZE_T len)
{ (void)h; (void)cls; (void)info; (void)len; return TRUE; }

REXAPI BOOL WINAPI rex_SetProcessDEPPolicy(DWORD flags)
{ (void)flags; return TRUE; }

/* Windows 9x has no call that turns a process handle into a process id.
 * Two handles to one process share the kernel object in the handle table
 * (rexsh_9x_object, shimapi11.c): the processes of the system are opened one
 * after the other until one gives the same object as the caller's handle. */
DWORD rexsh_9x_object(HANDLE h);
static DWORD pid9x(HANDLE h)
{
    typedef HANDLE (WINAPI *CTS)(DWORD, DWORD);
    typedef struct { DWORD dwSize, cntUsage, th32ProcessID; ULONG_PTR heap; DWORD mod, threads, parent; LONG pri; DWORD flags; char exe[MAX_PATH]; } PE;
    typedef BOOL (WINAPI *PF)(HANDLE, PE *);
    static DWORD last_obj, last_pid;
    HMODULE k = GetModuleHandleA("KERNEL32.DLL");
    CTS cts = (CTS)GetProcAddress(k, "CreateToolhelp32Snapshot");
    PF pf = (PF)GetProcAddress(k, "Process32First"), pn = (PF)GetProcAddress(k, "Process32Next");
    DWORD obj = rexsh_9x_object(h), pid = 0; HANDLE s, hp; PE pe; BOOL ok;
    if (!obj || !cts || !pf || !pn) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    if (obj == last_obj && last_pid) {                  /* the last answer, if it still holds */
        hp = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, last_pid);
        if (hp) { ok = rexsh_9x_object(hp) == obj; CloseHandle(hp); if (ok) return last_pid; }
    }
    s = cts(2 /* TH32CS_SNAPPROCESS */, 0);
    if (s == INVALID_HANDLE_VALUE) return 0;
    pe.dwSize = sizeof pe;
    for (ok = pf(s, &pe); ok && !pid; ok = pn(s, &pe)) {
        hp = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pe.th32ProcessID);
        if (hp) { if (rexsh_9x_object(hp) == obj) pid = pe.th32ProcessID; CloseHandle(hp); }
        pe.dwSize = sizeof pe;
    }
    CloseHandle(s);
    if (pid) { last_obj = obj; last_pid = pid; } else SetLastError(ERROR_INVALID_HANDLE);
    return pid;
}

/* GetProcessId via the documented-but-late export, implemented over ntdll. */
typedef LONG (WINAPI *PFN_NTQIP)(HANDLE, int, PVOID, ULONG, PULONG);
DWORD rexsh_real_pid(HANDLE h)                  /* the system's id (for REXSHIM's own use) */
{
    /* PROCESS_BASIC_INFORMATION: ExitStatus, PebBaseAddress, AffinityMask,
     * BasePriority, UniqueProcessId, InheritedFromUniqueProcessId */
    struct { PVOID exitst; PVOID peb; ULONG_PTR aff; LONG pri;
             ULONG_PTR pid; ULONG_PTR ppid; } pbi;
    PFN_NTQIP q;
    HMODULE nt = GetModuleHandleA("ntdll.dll");
    if (h == GetCurrentProcess()) return GetCurrentProcessId();
    if (GetVersion() & 0x80000000UL) return pid9x(h);
    if (nt) {
        q = (PFN_NTQIP)GetProcAddress(nt, "NtQueryInformationProcess");
        if (q) {
            memset(&pbi, 0, sizeof(pbi));
            if (q(h, 0 /*ProcessBasicInformation*/, &pbi, sizeof(pbi), NULL) == 0)
                return (DWORD)pbi.pid;
        }
    }
    return 0;
}
/* what the program sees (rexpid.h: the complement on Windows 9x) */
REXAPI DWORD WINAPI rex_GetProcessId(HANDLE h) { return rexpid_flip(rexsh_real_pid(h)); }
REXAPI DWORD WINAPI rex_GetCurrentProcessId(void) { return rexpid_flip(GetCurrentProcessId()); }
REXAPI HANDLE WINAPI rex_OpenProcess(DWORD access, BOOL inherit, DWORD pid) { return OpenProcess(access, inherit, rexpid_flip(pid)); }
/* Windows 9x: Chromium ends helper processes with TerminateProcess(GetCurrentProcess(), code) and
 * crashes on purpose when that returns.  Measured on Windows 95 (Electron 44 utility process):
 * it returned.  A process that asks to end itself and comes back here ends with ExitProcess. */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
REXAPI BOOL WINAPI rex_TerminateProcess(HANDLE h, UINT code)
{
    BOOL r = TerminateProcess(h, code); DWORD e = GetLastError();
    if (!(GetVersion() & 0x80000000UL)) return r;
    if (h == GetCurrentProcess() || (h && rexsh_real_pid(h) == GetCurrentProcessId())) {
        rexsh_trace("TerminateProcess of itself returned", "", (DWORD)r, e);
        ExitProcess(code);
    }
    SetLastError(e);
    return r;
}
REXAPI DWORD WINAPI rex_GetWindowThreadProcessId(HWND w, LPDWORD pid)
{
    DWORD t = GetWindowThreadProcessId(w, pid);
    if (t && pid) *pid = rexpid_flip(*pid);
    return t;
}
/* asked by RexWantsOverride (shimapi17.c): on Windows 9x these go through REXSHIM although the system has them */
int rexsh_pid_override(const char *name)
{
    static const char *const names[] = {
        "GetCurrentProcessId", "OpenProcess", "GetWindowThreadProcessId", "CreateToolhelp32Snapshot",
        "Process32First", "Process32Next", "Thread32First", "Thread32Next", "Module32First", "Module32Next",
        "Heap32ListFirst", "Heap32ListNext", "Heap32First", "Heap32Next", "Toolhelp32ReadProcessMemory",
        "TerminateProcess" };
    int i;
    if (!(GetVersion() & 0x80000000UL)) return 0;
    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++) if (!rexl_ncmp(name, names[i])) return 1;
    return 0;
}

/* ======================================================================== */
/*  Module helpers                                                          */
/* ======================================================================== */
REXAPI BOOL WINAPI
rex_GetModuleHandleExA(DWORD flags, LPCSTR name, HMODULE *out)
{
    HMODULE h;
    if (out == NULL) return FALSE;
    if (flags & GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS) {
        MEMORY_BASIC_INFORMATION mbi;
        if (VirtualQuery((LPCVOID)name, &mbi, sizeof(mbi)) == 0) return FALSE;
        h = (HMODULE)mbi.AllocationBase;
    } else {
        h = GetModuleHandleA(name);
    }
    if (h == NULL) { *out = NULL; return FALSE; }
    if ((flags & GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT) == 0) {
        char path[MAX_PATH];
        if (GetModuleFileNameA(h, path, MAX_PATH)) LoadLibraryA(path); /* pin */
    }
    *out = h;
    return TRUE;
}

/* ======================================================================== */
/*  Long path names                                                         */
/* ======================================================================== */
REXAPI DWORD WINAPI
rex_GetLongPathNameA(LPCSTR shortp, LPSTR buf, DWORD cch)
{
    char work[MAX_PATH];
    char out[MAX_PATH];
    int  oi = 0, i = 0;

    if (shortp == NULL) return 0;
    rexl_strcpyn(work, shortp, MAX_PATH);
    out[0] = '\0';

    /* Preserve a drive or UNC prefix verbatim. */
    if (work[0] && work[1] == ':') { out[oi++]=work[0]; out[oi++]=':'; i=2;
        if (work[2]=='\\'||work[2]=='/') out[oi++]=work[i++]; }
    else if (work[0]=='\\'&&work[1]=='\\') { out[oi++]='\\'; out[oi++]='\\'; i=2; }

    while (work[i]) {
        char comp[MAX_PATH]; int ci = 0;
        WIN32_FIND_DATAA fd;
        HANDLE fh;
        char probe[MAX_PATH];
        while (work[i] && work[i] != '\\' && work[i] != '/')
            comp[ci++] = work[i++];
        comp[ci] = '\0';
        while (work[i] == '\\' || work[i] == '/') i++;

        out[oi] = '\0';
        rexl_strcpyn(probe, out, MAX_PATH);
        if (oi && out[oi-1] != '\\' && out[oi-1] != ':') lstrcatA(probe, "\\");
        lstrcatA(probe, comp);

        fh = FindFirstFileA(probe, &fd);
        if (fh != INVALID_HANDLE_VALUE) {
            if (oi && out[oi-1] != '\\' && out[oi-1] != ':') out[oi++]='\\';
            rexl_strcpyn(out+oi, fd.cFileName, MAX_PATH-oi);
            oi += lstrlenA(out+oi);
            FindClose(fh);
        } else {
            if (oi && out[oi-1] != '\\' && out[oi-1] != ':') out[oi++]='\\';
            rexl_strcpyn(out+oi, comp, MAX_PATH-oi);
            oi += lstrlenA(out+oi);
        }
    }
    out[oi] = '\0';

    if (buf && cch > (DWORD)oi) { lstrcpyA(buf, out); return (DWORD)oi; }
    return (DWORD)oi + 1;               /* required size incl. NUL           */
}

/* ======================================================================== */
/*  Large-file positioning                                                  */
/* ======================================================================== */
REXAPI BOOL WINAPI rex_GetFileSizeEx(HANDLE h, PLARGE_INTEGER sz)
{
    DWORD lo, hi = 0;
    lo = GetFileSize(h, &hi);
    if (lo == INVALID_FILE_SIZE && GetLastError() != NO_ERROR) return FALSE;
    sz->LowPart = lo; sz->HighPart = (LONG)hi;
    return TRUE;
}
REXAPI BOOL WINAPI
rex_SetFilePointerEx(HANDLE h, LARGE_INTEGER mv, PLARGE_INTEGER newp, DWORD method)
{
    LONG hi = mv.HighPart;
    DWORD lo = SetFilePointer(h, mv.LowPart, &hi, method);
    if (lo == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR) return FALSE;
    if (newp) { newp->LowPart = lo; newp->HighPart = hi; }
    return TRUE;
}

/* ======================================================================== */
/*  Monitor (single-display fallback)                                       */
/* ======================================================================== */
REXAPI HMONITOR WINAPI rex_MonitorFromWindow(HWND hw, DWORD flags)
{ (void)hw; (void)flags; return REX_PRIMARY_MONITOR; }
REXAPI HMONITOR WINAPI rex_MonitorFromPoint(POINT pt, DWORD flags)
{ (void)pt; (void)flags; return REX_PRIMARY_MONITOR; }
REXAPI HMONITOR WINAPI rex_MonitorFromRect(LPCRECT r, DWORD flags)
{ (void)r; (void)flags; return REX_PRIMARY_MONITOR; }
REXAPI BOOL WINAPI rex_GetMonitorInfoA(HMONITOR m, LPMONITORINFO mi)
{
    (void)m;
    if (mi == NULL || mi->cbSize < sizeof(MONITORINFO)) return FALSE;
    mi->rcMonitor.left = 0; mi->rcMonitor.top = 0;
    mi->rcMonitor.right  = GetSystemMetrics(SM_CXSCREEN);
    mi->rcMonitor.bottom = GetSystemMetrics(SM_CYSCREEN);
    /* NT 3.x has no SPI_GETWORKAREA: without an answer the work area stayed
     * empty, and Gecko, which clamps every new window to it, made each
     * dialog and secondary window 102 x 26 at (-102,-26) - off the screen */
    if (!SystemParametersInfoA(SPI_GETWORKAREA, 0, &mi->rcWork, 0) || mi->rcWork.right <= mi->rcWork.left ||
        mi->rcWork.bottom <= mi->rcWork.top)
        mi->rcWork = mi->rcMonitor;
    mi->dwFlags = MONITORINFOF_PRIMARY;
    return TRUE;
}
REXAPI BOOL WINAPI
rex_EnumDisplayMonitors(HDC hdc, LPCRECT clip, MONITORENUMPROC cb, LPARAM lp)
{
    RECT r;
    (void)clip;
    r.left = 0; r.top = 0;
    r.right  = GetSystemMetrics(SM_CXSCREEN);
    r.bottom = GetSystemMetrics(SM_CYSCREEN);
    if (cb) return cb(REX_PRIMARY_MONITOR, hdc, &r, lp);
    return TRUE;
}

/* ======================================================================== */
/*  Registry convenience (XP+)                                             */
/* ======================================================================== */
REXAPI LONG WINAPI
rex_RegGetValueA(HKEY root, LPCSTR subkey, LPCSTR value, DWORD flags,
                 LPDWORD type, PVOID data, LPDWORD pcb)
{
    HKEY  k;
    LONG  rc;
    DWORD t = 0;
    (void)flags;
    rc = RegOpenKeyExA(root, subkey, 0, KEY_QUERY_VALUE, &k);
    if (rc != ERROR_SUCCESS) return rc;
    rc = RegQueryValueExA(k, value, NULL, &t, (LPBYTE)data, pcb);
    RegCloseKey(k);
    if (rc == ERROR_SUCCESS && type) *type = t;
    return rc;
}
