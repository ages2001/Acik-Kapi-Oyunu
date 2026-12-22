/*
 * shimapi205.c - RetroExtender shim, batch 205: what a process or thread is asked
 * and told by programs of Windows 8 and later
 * by ages2001
 *
 * Found by tools/apiscan.py over the program corpus (docs/CORPUS.md): functions
 * programs are bound to at the start and that only answered "not available".
 *
 *   kernel32  GetCurrentProcessorNumberEx GetProcessGroupAffinity
 *             Get/SetThreadIdealProcessorEx Get/SetThreadInformation
 *             Get/SetProcessInformation Get/SetProcessMitigationPolicy
 *             Get/SetProcessPriorityBoost Get/SetThreadPriorityBoost
 *             GetProcessIoCounters GetLargePageMinimum PrefetchVirtualMemory
 *             VirtualAllocExNuma MapViewOfFileExNuma CreateRemoteThreadEx
 *             GetFirmwareType GetTempPath2A/W WerSetFlags WerGetFlags
 *             GetSystemWow64DirectoryA/W Wow64Disable/Revert/EnableWow64FsRedirection
 *             GetEnabledXStateFeatures GetXStateFeaturesMask SetXStateFeaturesMask
 *             LocateXStateFeature InitializeContext InitializeContext2 CopyContext
 *             AppPolicyGet...  GetSystemCpuSetInformation Get/Set...CpuSets
 *   user32    IsTouchWindow UpdateLayeredWindowIndirect
 *             GetAwarenessFromDpiAwarenessContext
 *   shcore    GetDpiForMonitor SetProcessDpiAwareness GetProcessDpiAwareness
 *             GetScaleFactorForMonitor GetScaleFactorForDevice
 *             GetDpiForShellUIComponent GetFeatureEnabledState ...
 *   bcryptprimitives  ProcessPrng
 *
 * The rule for a class of information the system knows nothing about: a
 * question gets the true answer (no mitigation is on, every page has normal
 * priority, nothing is throttled); a wish that is fulfilled anyway succeeds;
 * every other wish fails with the error a Windows before that class gives,
 * ERROR_INVALID_PARAMETER, which programs are written to expect.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define HOST205(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)
#ifndef ERROR_NOT_SUPPORTED
#define ERROR_NOT_SUPPORTED 50
#endif
#ifndef ERROR_BAD_LENGTH
#define ERROR_BAD_LENGTH 24
#endif

ULONG WINAPI rex_RtlNtStatusToDosError(LONG st);
REXAPI DWORD WINAPI rex_GetCurrentProcessorNumber(void);
REXAPI LPVOID WINAPI rex_VirtualAllocEx(HANDLE p, LPVOID a, SIZE_T n, DWORD t, DWORD pr);
REXAPI BOOLEAN WINAPI rex_SystemFunction036(PVOID buf, ULONG len);
REXAPI UINT WINAPI rex_GetDpiForSystem(void);
REXAPI BOOL WINAPI rex_UpdateLayeredWindow(HWND h, HDC d, POINT *p, SIZE *s, HDC sd, POINT *sp, COLORREF k, LPVOID bf, DWORD f);

typedef struct { WORD Group; BYTE Number, Reserved; } PN205;                        /* PROCESSOR_NUMBER */
typedef LONG (WINAPI *PQIP)(HANDLE, int, PVOID, ULONG, PULONG);

static BOOL no205(DWORD e) { SetLastError(e); return FALSE; }
static PQIP nt205(const char *fn) { return (PQIP)rexl_proc("NTDLL.DLL", fn); }
static BOOL st205(LONG st) { if (st >= 0) return TRUE; SetLastError(rex_RtlNtStatusToDosError(st)); return FALSE; }

/* is this a process / a thread?  (pseudo handles are) */
static BOOL isproc205(HANDLE h)
{
    DWORD x;
    if (h == GetCurrentProcess()) return TRUE;
    return GetExitCodeProcess(h, &x);                                                /* (sets the error) */
}
static BOOL isthread205(HANDLE h)
{
    DWORD x;
    if (h == GetCurrentThread()) return TRUE;
    return GetExitCodeThread(h, &x);
}
static DWORD ncpu205(void) { SYSTEM_INFO si; GetSystemInfo(&si); return si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1; }

/* ---- processors: one group ------------------------------------------------------ */
REXAPI void WINAPI rex_GetCurrentProcessorNumberEx(PN205 *p)
{
    typedef void (WINAPI *P)(PN205 *); HOST205(P, "GetCurrentProcessorNumberEx");
    if (f) { f(p); return; }
    p->Group = 0; p->Number = (BYTE)rex_GetCurrentProcessorNumber(); p->Reserved = 0;
}
REXAPI BOOL WINAPI rex_GetProcessGroupAffinity(HANDLE h, PUSHORT n, PUSHORT a)
{
    typedef BOOL (WINAPI *P)(HANDLE, PUSHORT, PUSHORT); HOST205(P, "GetProcessGroupAffinity"); USHORT c;
    if (f) return f(h, n, a);
    if (!isproc205(h)) return FALSE;
    if (!n) return no205(ERROR_NOACCESS);
    c = *n; *n = 1;
    if (!c) return no205(ERROR_INSUFFICIENT_BUFFER);
    a[0] = 0;
    return TRUE;
}
/* Which processors a thread may use: Windows NT 3.1 has the information class
 * (ThreadAffinityMask), only not the Win32 function.  -> the mask before, 0: error */
REXAPI DWORD_PTR WINAPI rex_SetThreadAffinityMask(HANDLE h, DWORD_PTR m)
{
    typedef DWORD_PTR (WINAPI *P)(HANDLE, DWORD_PTR); typedef LONG (WINAPI *PS)(HANDLE, int, PVOID, ULONG); HOST205(P, "SetThreadAffinityMask");
    SYSTEM_INFO si; DWORD_PTR b[8], was; PQIP q; PS s; ULONG n;
    if (f) return f(h, m);
    if (!isthread205(h)) return 0;
    GetSystemInfo(&si);
    if (!m || (m & ~(DWORD_PTR)si.dwActiveProcessorMask)) { SetLastError(ERROR_INVALID_PARAMETER); return 0; }
    memset(b, 0, sizeof b);
    q = nt205("NtQueryInformationThread"); s = (PS)rexl_proc("NTDLL.DLL", "NtSetInformationThread");
    if (!q || !s) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    if (!st205(q(h, 0, b, sizeof(void *) == 8 ? 48 : 28, &n))) return 0;
    was = b[4];
    return st205(s(h, 4, &m, sizeof m)) ? (was ? was : (DWORD_PTR)si.dwActiveProcessorMask) : 0;
}
/* The processor a thread likes best is a hint.  Windows NT 4.0 and later keep
 * it (SetThreadIdealProcessor; MAXIMUM_PROCESSORS only asks); before that it is
 * kept here, by the thread's number. */
#define IDEAL205 64
static struct { DWORD tid; BYTE cpu; } g_id205[IDEAL205];
static DWORD tid205(HANDLE h)
{
    DWORD_PTR b[8]; PQIP q; ULONG n;
    if (h == GetCurrentThread()) return GetCurrentThreadId();
    memset(b, 0, sizeof b);
    q = nt205("NtQueryInformationThread");                                           /* ThreadBasicInformation: status, TEB, process, thread */
    return q && q(h, 0, b, sizeof(DWORD_PTR) * 7 > 28 ? 48 : 28, &n) >= 0 ? (DWORD)b[3] : 0;
}
static DWORD ideal205(HANDLE h, int set)                                             /* -> the one before; 0xFFFFFFFF: error */
{
    typedef DWORD (WINAPI *P)(HANDLE, DWORD); HOST205(P, "SetThreadIdealProcessor"); DWORD t; int i, was = 0;
    if (f) {
        DWORD r = f(h, set < 0 ? (sizeof(void *) == 8 ? 64 : 32) : (DWORD)set);
        if (r != 0xFFFFFFFFUL || GetLastError() != ERROR_CALL_NOT_IMPLEMENTED) return r;
    }
    if (!isthread205(h)) return 0xFFFFFFFFUL;
    t = tid205(h);
    for (i = 0; i < IDEAL205; i++) if (t && g_id205[i].tid == t) { was = g_id205[i].cpu; break; }
    if (set >= 0 && t) {
        if (i == IDEAL205) i = (int)(t % IDEAL205);
        g_id205[i].tid = t; g_id205[i].cpu = (BYTE)set;
    }
    return (DWORD)was;
}
REXAPI DWORD WINAPI rex_SetThreadIdealProcessor(HANDLE h, DWORD n)                    /* MAXIMUM_PROCESSORS: only asked */
{
    if (n > (sizeof(void *) == 8 ? 64UL : 32UL) || (n < (sizeof(void *) == 8 ? 64UL : 32UL) && n >= ncpu205())) { SetLastError(ERROR_INVALID_PARAMETER); return 0xFFFFFFFFUL; }
    return ideal205(h, n == (sizeof(void *) == 8 ? 64UL : 32UL) ? -1 : (int)n);
}
REXAPI BOOL WINAPI rex_GetThreadIdealProcessorEx(HANDLE h, PN205 *p)
{
    typedef BOOL (WINAPI *P)(HANDLE, PN205 *); HOST205(P, "GetThreadIdealProcessorEx"); DWORD r;
    if (f) return f(h, p);
    r = ideal205(h, -1);
    if (r == 0xFFFFFFFFUL) return FALSE;
    if (!p) return no205(ERROR_NOACCESS);
    p->Group = 0; p->Number = (BYTE)r; p->Reserved = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetThreadIdealProcessorEx(HANDLE h, PN205 *p, PN205 *old)
{
    typedef BOOL (WINAPI *P)(HANDLE, PN205 *, PN205 *); HOST205(P, "SetThreadIdealProcessorEx"); DWORD r;
    if (f) return f(h, p, old);
    if (!p) return no205(ERROR_NOACCESS);
    if (p->Group || p->Reserved || p->Number >= ncpu205()) return no205(ERROR_INVALID_PARAMETER);
    r = ideal205(h, p->Number);
    if (r == 0xFFFFFFFFUL) return FALSE;
    if (old) { old->Group = 0; old->Number = (BYTE)r; old->Reserved = 0; }
    return TRUE;
}

/* ---- information classes of threads and processes ------------------------------- */
typedef struct { ULONG Version, ControlMask, StateMask; } THROT205;                  /* THREAD_ / PROCESS_POWER_THROTTLING_STATE */

/* a wish about throttling: "never" (bit in the control mask, none in the state)
 * and "as the system likes" (no control bit) are what these systems do */
static BOOL throttle205(const THROT205 *t, DWORD n, ULONG known)
{
    if (n != sizeof *t) return no205(ERROR_BAD_LENGTH);
    if (t->Version != 1 || (t->ControlMask & ~known) || (t->StateMask & ~t->ControlMask) || t->StateMask) return no205(ERROR_INVALID_PARAMETER);
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetThreadInformation(HANDLE h, int cls, LPVOID p, DWORD n)
{
    typedef BOOL (WINAPI *P)(HANDLE, int, LPVOID, DWORD); HOST205(P, "SetThreadInformation");
    if (f) return f(h, cls, p, n);
    if (!isthread205(h)) return FALSE;
    if (cls == 0) {                                                                  /* ThreadMemoryPriority: 5 is what every page has */
        if (n != 4) return no205(ERROR_BAD_LENGTH);
        return *(ULONG *)p == 5 ? TRUE : no205(ERROR_INVALID_PARAMETER);
    }
    if (cls == 3) return throttle205((const THROT205 *)p, n, 1);                     /* ThreadPowerThrottling */
    return no205(ERROR_INVALID_PARAMETER);
}
REXAPI BOOL WINAPI rex_GetThreadInformation(HANDLE h, int cls, LPVOID p, DWORD n)
{
    typedef BOOL (WINAPI *P)(HANDLE, int, LPVOID, DWORD); HOST205(P, "GetThreadInformation");
    if (f) return f(h, cls, p, n);
    if (!isthread205(h)) return FALSE;
    if (cls == 0 || cls == 1) {
        if (n != 4) return no205(ERROR_BAD_LENGTH);
        if (cls == 0) { *(ULONG *)p = 5; return TRUE; }                              /* MEMORY_PRIORITY_NORMAL */
        {   /* ThreadAbsoluteCpuPriority: the priority the scheduler uses */
            DWORD_PTR b[8]; PQIP q = nt205("NtQueryInformationThread"); ULONG got; int k = sizeof(void *) == 8 ? 48 : 28;
            if (!q) return no205(ERROR_INVALID_PARAMETER);
            if (!st205(q(h, 0, b, (ULONG)k, &got))) return FALSE;
            *(LONG *)p = *(LONG *)((BYTE *)b + k - 8);
            return TRUE;
        }
    }
    if (cls == 3) {
        if (n != sizeof(THROT205)) return no205(ERROR_BAD_LENGTH);
        ((THROT205 *)p)->Version = 1; ((THROT205 *)p)->ControlMask = ((THROT205 *)p)->StateMask = 0;
        return TRUE;
    }
    return no205(ERROR_INVALID_PARAMETER);
}
REXAPI BOOL WINAPI rex_SetProcessInformation(HANDLE h, int cls, LPVOID p, DWORD n)
{
    typedef BOOL (WINAPI *P)(HANDLE, int, LPVOID, DWORD); HOST205(P, "SetProcessInformation");
    if (f) return f(h, cls, p, n);
    if (!isproc205(h)) return FALSE;
    if (cls == 0) {                                                                  /* ProcessMemoryPriority */
        if (n != 4) return no205(ERROR_BAD_LENGTH);
        return *(ULONG *)p == 5 ? TRUE : no205(ERROR_INVALID_PARAMETER);
    }
    if (cls == 4) return throttle205((const THROT205 *)p, n, 1 | 4);                 /* ProcessPowerThrottling: speed, timer resolution */
    return no205(ERROR_INVALID_PARAMETER);
}
REXAPI BOOL WINAPI rex_GetProcessInformation(HANDLE h, int cls, LPVOID p, DWORD n)
{
    typedef BOOL (WINAPI *P)(HANDLE, int, LPVOID, DWORD); HOST205(P, "GetProcessInformation");
    if (f) return f(h, cls, p, n);
    if (!isproc205(h)) return FALSE;
    switch (cls) {
    case 0:
        if (n != 4) return no205(ERROR_BAD_LENGTH);
        *(ULONG *)p = 5;
        return TRUE;
    case 4:
        if (n != sizeof(THROT205)) return no205(ERROR_BAD_LENGTH);
        ((THROT205 *)p)->Version = 1; ((THROT205 *)p)->ControlMask = ((THROT205 *)p)->StateMask = 0;
        return TRUE;
    case 7:                                                                          /* ProcessProtectionLevelInfo: PROTECTION_LEVEL_NONE */
        if (n != 4) return no205(ERROR_BAD_LENGTH);
        *(DWORD *)p = 0xFFFFFFFEUL;
        return TRUE;
    case 9:                                                                          /* ProcessMachineTypeInfo: machine, 0, runs in user and system mode */
        if (n != 8) return no205(ERROR_BAD_LENGTH);
        ((WORD *)p)[0] = sizeof(void *) == 8 ? 0x8664 : 0x014C; ((WORD *)p)[1] = 0; ((DWORD *)p)[1] = 1 | 2;
        return TRUE;
    }
    return no205(ERROR_INVALID_PARAMETER);
}

/* Mitigation policies: none is on, none can be switched on.  Data execution
 * prevention of XP SP3 is told as it is. */
static DWORD msize205(int pol)
{
    if (pol == 0) return 8;
    if (pol == 5) return sizeof(void *) == 8 ? 8 : 8;                                /* ULONG64: the options this Windows knows */
    return pol >= 1 && pol <= 14 && pol != 11 ? 4 : 0;
}
REXAPI BOOL WINAPI rex_GetProcessMitigationPolicy(HANDLE h, int pol, PVOID p, SIZE_T n)
{
    typedef BOOL (WINAPI *P)(HANDLE, int, PVOID, SIZE_T); typedef BOOL (WINAPI *PD)(HANDLE, LPDWORD, PBOOL);
    HOST205(P, "GetProcessMitigationPolicy"); PD d; DWORD fl = 0; BOOL perm = FALSE, r;
    if (f) return f(h, pol, p, n);
    if (!isproc205(h)) return FALSE;
    if (!p || !msize205(pol) || (pol != 5 ? n != msize205(pol) : n != 8 && n != 16 && n != 24)) return no205(ERROR_INVALID_PARAMETER);
    memset(p, 0, n);
    if (pol == 0 && (d = (PD)rexl_proc("KERNEL32.DLL", "GetProcessDEPPolicy")) != 0) {
        r = d(h, &fl, &perm);
        if (r) { *(DWORD *)p = fl & 3; ((BYTE *)p)[4] = (BYTE)(perm != 0); }
    }
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetProcessMitigationPolicy(int pol, PVOID p, SIZE_T n)
{
    typedef BOOL (WINAPI *P)(int, PVOID, SIZE_T); typedef BOOL (WINAPI *PD)(DWORD); HOST205(P, "SetProcessMitigationPolicy"); PD d;
    if (f) return f(pol, p, n);
    if (!p || !msize205(pol) || pol == 5 || n != msize205(pol)) return no205(ERROR_INVALID_PARAMETER);
    if (pol == 0 && (*(DWORD *)p & 1) && (d = (PD)rexl_proc("KERNEL32.DLL", "SetProcessDEPPolicy")) != 0) return d(*(DWORD *)p & 3);
    return *(DWORD *)p ? no205(ERROR_INVALID_PARAMETER) : TRUE;                      /* (all switches off: so it is) */
}

/* ---- priority boost: Windows NT before 4.0 always boosts ------------------------- */
static BOOL boost205(HANDLE h, BOOL off, int thread)
{
    if (!(thread ? isthread205(h) : isproc205(h))) return FALSE;
    return off ? no205(ERROR_NOT_SUPPORTED) : TRUE;
}
#define BOOST205(name, thr) \
REXAPI BOOL WINAPI rex_Set##name(HANDLE h, BOOL off) \
{ \
    typedef BOOL (WINAPI *P)(HANDLE, BOOL); HOST205(P, "Set" #name); \
    if (f) { BOOL r = f(h, off); if (r || GetLastError() != ERROR_CALL_NOT_IMPLEMENTED) return r; } \
    return boost205(h, off, thr); \
} \
REXAPI BOOL WINAPI rex_Get##name(HANDLE h, PBOOL off) \
{ \
    typedef BOOL (WINAPI *P)(HANDLE, PBOOL); HOST205(P, "Get" #name); \
    if (f) { BOOL r = f(h, off); if (r || GetLastError() != ERROR_CALL_NOT_IMPLEMENTED) return r; } \
    if (!boost205(h, FALSE, thr)) return FALSE; \
    *off = FALSE; \
    return TRUE; \
}
BOOST205(ProcessPriorityBoost, 0)
BOOST205(ThreadPriorityBoost, 1)

/* ---- counters and memory --------------------------------------------------------- */
REXAPI BOOL WINAPI rex_GetProcessIoCounters(HANDLE h, PVOID io)
{
    typedef BOOL (WINAPI *P)(HANDLE, PVOID); HOST205(P, "GetProcessIoCounters"); PQIP q; ULONG n;
    if (f) return f(h, io);
    q = nt205("NtQueryInformationProcess");
    if (!q) return no205(ERROR_CALL_NOT_IMPLEMENTED);
    return st205(q(h, 2, io, 48, &n));                                               /* ProcessIoCounters: the error of a kernel that does not count */
}
REXAPI SIZE_T WINAPI rex_GetLargePageMinimum(void)
{
    typedef SIZE_T (WINAPI *P)(void); HOST205(P, "GetLargePageMinimum");
    return f ? f() : 0;                                                              /* "large pages are not supported" */
}
/* Bring pages in before they are needed: read a byte of each.  A hint: what is
 * more than half of the free memory stays out, or the pages read first are
 * thrown out for the last ones. */
typedef struct { PVOID a; SIZE_T n; } RANGE205;
REXAPI BOOL WINAPI rex_PrefetchVirtualMemory(HANDLE h, ULONG_PTR n, RANGE205 *r, ULONG fl)
{
    typedef BOOL (WINAPI *P)(HANDLE, ULONG_PTR, RANGE205 *, ULONG); HOST205(P, "PrefetchVirtualMemory");
    MEMORYSTATUS ms; SIZE_T left; ULONG_PTR i; SYSTEM_INFO si; BYTE x; DWORD got;
    if (f) return f(h, n, r, fl);
    if (!isproc205(h)) return FALSE;
    if (!n || !r || fl) return no205(ERROR_INVALID_PARAMETER);
    ms.dwLength = sizeof ms; GlobalMemoryStatus(&ms); left = ms.dwAvailPhys / 2;
    GetSystemInfo(&si);
    for (i = 0; i < n; i++) {
        BYTE *a = (BYTE *)r[i].a, *e = a + r[i].n;
        while (a < e && left >= si.dwPageSize) {
            MEMORY_BASIC_INFORMATION mi; BYTE *end;
            if (VirtualQueryEx(h, a, &mi, sizeof mi) != sizeof mi) break;
            end = (BYTE *)mi.BaseAddress + mi.RegionSize;
            if (mi.State == MEM_COMMIT && !(mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
                for (; a < e && a < end && left >= si.dwPageSize; a += si.dwPageSize, left -= si.dwPageSize)
                    if (!ReadProcessMemory(h, a, &x, 1, (void *)&got)) break;
            if (end <= a && a < end) break;
            a = end;
        }
    }
    return TRUE;
}
REXAPI LPVOID WINAPI rex_VirtualAllocExNuma(HANDLE h, LPVOID a, SIZE_T n, DWORD t, DWORD pr, DWORD node)
{
    typedef LPVOID (WINAPI *P)(HANDLE, LPVOID, SIZE_T, DWORD, DWORD, DWORD); HOST205(P, "VirtualAllocExNuma");
    if (f) return f(h, a, n, t, pr, node);
    if (node && node != 0xFFFFFFFFUL) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }     /* one node, or no wish */
    return rex_VirtualAllocEx(h, a, n, t, pr);
}
REXAPI LPVOID WINAPI rex_MapViewOfFileExNuma(HANDLE m, DWORD acc, DWORD hi, DWORD lo, SIZE_T n, LPVOID at, DWORD node)
{
    typedef LPVOID (WINAPI *P)(HANDLE, DWORD, DWORD, DWORD, SIZE_T, LPVOID, DWORD); HOST205(P, "MapViewOfFileExNuma");
    if (f) return f(m, acc, hi, lo, n, at, node);
    if (node && node != 0xFFFFFFFFUL) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    return MapViewOfFileEx(m, acc, hi, lo, n, at);
}

/* A thread in another process with attributes: the processors it may use and the
 * one it likes best can be given; everything else in a list belongs to
 * CreateProcess.  (The list is REX's own, shimapi9.c: these systems have none.) */
#include "attrlist.h"
typedef struct { DWORD_PTR Mask; WORD Group, Reserved[3]; } GAFF205;
REXAPI HANDLE WINAPI rex_CreateRemoteThreadEx(HANDLE h, LPSECURITY_ATTRIBUTES sa, SIZE_T st, LPTHREAD_START_ROUTINE fn, LPVOID arg,
                                              DWORD fl, LPVOID list, LPDWORD id)
{
    typedef HANDLE (WINAPI *P)(HANDLE, LPSECURITY_ATTRIBUTES, SIZE_T, LPTHREAD_START_ROUTINE, LPVOID, DWORD, LPVOID, LPDWORD);
    typedef HANDLE (WINAPI *PR)(HANDLE, LPSECURITY_ATTRIBUTES, SIZE_T, LPTHREAD_START_ROUTINE, LPVOID, DWORD, LPDWORD);
    const RXAL *l = (const RXAL *)list; const PN205 *ideal = NULL; const GAFF205 *aff = NULL; HANDLE t; DWORD i, dummy, how;
    HOST205(P, "CreateRemoteThreadEx");
    if (f) return f(h, sa, st, fn, arg, fl, list, id);
    for (i = 0; l && i < l->count; i++) {
        if (l->a[i].attr == 0x30003 && l->a[i].size == sizeof(GAFF205)) aff = (const GAFF205 *)l->a[i].value;        /* ..._GROUP_AFFINITY */
        else if (l->a[i].attr == 0x30005 && l->a[i].size == sizeof(PN205)) ideal = (const PN205 *)l->a[i].value;     /* ..._IDEAL_PROCESSOR */
        else { SetLastError(ERROR_NOT_SUPPORTED); return NULL; }
    }
    if ((aff && (aff->Group || !aff->Mask)) || (ideal && (ideal->Group || ideal->Number >= ncpu205()))) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (!id) id = &dummy;                                                            /* (Windows 9x wants one) */
    how = (fl & ~0x10000UL) | (aff || ideal ? CREATE_SUSPENDED : 0);                 /* (STACK_SIZE_PARAM_IS_A_RESERVATION: XP) */
    if (h == GetCurrentProcess()) t = CreateThread(sa, st, fn, arg, how, id);
    else {
        PR r = (PR)rexl_proc("KERNEL32.DLL", "CreateRemoteThread");
        if (!r) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return NULL; }
        t = r(h, sa, st, fn, arg, how, id);
    }
    if (t && (aff || ideal)) {
        if (aff && !rex_SetThreadAffinityMask(t, aff->Mask)) {
            DWORD e = GetLastError();
            TerminateThread(t, 0); CloseHandle(t); SetLastError(e);                  /* (it has not run yet) */
            return NULL;
        }
        if (ideal) ideal205(t, ideal->Number);
        if (!(fl & CREATE_SUSPENDED)) ResumeThread(t);
    }
    return t;
}

/* ---- the machine ------------------------------------------------------------------ */
REXAPI BOOL WINAPI rex_GetFirmwareType(int *t)
{
    typedef BOOL (WINAPI *P)(int *); HOST205(P, "GetFirmwareType");
    if (f) return f(t);
    if (!t) return no205(ERROR_INVALID_PARAMETER);
    *t = 1;                                                                          /* FirmwareTypeBios: none of these systems starts from UEFI */
    return TRUE;
}
/* the folder for temporary files; a service of the system would get one of its
 * own (%SystemRoot%\SystemTemp), which exists from Windows 11 on */
REXAPI DWORD WINAPI rex_GetTempPath2A(DWORD n, LPSTR b)
{
    typedef DWORD (WINAPI *P)(DWORD, LPSTR); HOST205(P, "GetTempPath2A");
    return f ? f(n, b) : GetTempPathA(n, b);
}
REXAPI DWORD WINAPI rex_GetTempPath2W(DWORD n, LPWSTR b)
{
    typedef DWORD (WINAPI *P)(DWORD, LPWSTR); HOST205(P, "GetTempPath2W"); char a[MAX_PATH + 4]; int k;
    if (f) return f(n, b);
    if (!(GetVersion() & 0x80000000UL)) return GetTempPathW(n, b);
    if (!GetTempPathA(sizeof a, a)) return 0;
    k = MultiByteToWideChar(CP_ACP, 0, a, -1, NULL, 0);
    if ((DWORD)k > n) return (DWORD)k;
    MultiByteToWideChar(CP_ACP, 0, a, -1, b, (int)n);
    return (DWORD)k - 1;
}
/* how a failure of this process is reported: kept and told; nothing on these
 * systems reports to Microsoft */
static DWORD g_wer205;
REXAPI LONG WINAPI rex_WerSetFlags(DWORD fl)
{
    typedef LONG (WINAPI *P)(DWORD); HOST205(P, "WerSetFlags");
    if (f) return f(fl);
    if (fl & ~0x3FFUL) return (LONG)0x80070057UL;
    g_wer205 = fl;
    return 0;
}
REXAPI LONG WINAPI rex_WerGetFlags(HANDLE h, PDWORD fl)
{
    typedef LONG (WINAPI *P)(HANDLE, PDWORD); HOST205(P, "WerGetFlags");
    if (f) return f(h, fl);
    if (!fl) return (LONG)0x80070057UL;
    if (h != GetCurrentProcess()) { if (!isproc205(h)) return (LONG)(0x80070000UL | (GetLastError() & 0xFFFF)); *fl = 0; return 0; }
    *fl = g_wer205;
    return 0;
}

/* ---- the 32-bit system on a 64-bit one: there is none here ------------------------ */
REXAPI UINT WINAPI rex_GetSystemWow64DirectoryA(LPSTR b, UINT n)
{
    typedef UINT (WINAPI *P)(LPSTR, UINT); HOST205(P, "GetSystemWow64DirectoryA");
    if (f) return f(b, n);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);                                        /* (documented for 32-bit Windows) */
    return 0;
}
REXAPI UINT WINAPI rex_GetSystemWow64DirectoryW(LPWSTR b, UINT n)
{
    typedef UINT (WINAPI *P)(LPWSTR, UINT); HOST205(P, "GetSystemWow64DirectoryW");
    if (f) return f(b, n);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}
REXAPI BOOL WINAPI rex_Wow64DisableWow64FsRedirection(PVOID *old)
{
    typedef BOOL (WINAPI *P)(PVOID *); HOST205(P, "Wow64DisableWow64FsRedirection");
    return f ? f(old) : no205(ERROR_INVALID_FUNCTION);                               /* (what 32-bit Windows answers) */
}
REXAPI BOOL WINAPI rex_Wow64RevertWow64FsRedirection(PVOID old)
{
    typedef BOOL (WINAPI *P)(PVOID); HOST205(P, "Wow64RevertWow64FsRedirection");
    return f ? f(old) : no205(ERROR_INVALID_FUNCTION);
}
REXAPI BOOLEAN WINAPI rex_Wow64EnableWow64FsRedirection(BOOLEAN on)
{
    typedef BOOLEAN (WINAPI *P)(BOOLEAN); HOST205(P, "Wow64EnableWow64FsRedirection");
    return f ? f(on) : (BOOLEAN)no205(ERROR_INVALID_FUNCTION);
}

/* ---- extended processor state (AVX): no system before Windows 7 SP1 saves it ------- */
REXAPI ULONGLONG WINAPI rex_GetEnabledXStateFeatures(void)
{
    typedef ULONGLONG (WINAPI *P)(void); HOST205(P, "GetEnabledXStateFeatures");
    return f ? f() : 0;
}
#ifdef _WIN64
#define CTXARCH205 0x00100000UL
#define CTXSIZE205 1232
#define CTXALIGN205 16
#define CTXFLAGOFF205 0x30
#define CTXPARTS205 0x1F
#else
#define CTXARCH205 0x00010000UL
#define CTXSIZE205 716
#define CTXALIGN205 4
#define CTXFLAGOFF205 0
#define CTXPARTS205 0x3F
#endif
REXAPI BOOL WINAPI rex_InitializeContext2(PVOID buf, DWORD fl, PVOID *ctx, PDWORD len, ULONGLONG comp)
{
    typedef BOOL (WINAPI *P)(PVOID, DWORD, PVOID *, PDWORD, ULONGLONG); HOST205(P, "InitializeContext2");
    DWORD need = CTXSIZE205 + CTXALIGN205 - 1; BYTE *p;
    if (f) return f(buf, fl, ctx, len, comp);
    if (!len) return no205(ERROR_INVALID_PARAMETER);
    if (!(fl & CTXARCH205)) return no205(ERROR_INVALID_PARAMETER);
    if (fl & 0x40) return no205(ERROR_NOT_SUPPORTED);                                /* CONTEXT_XSTATE */
    if (!buf || *len < need) { *len = need; return no205(ERROR_INSUFFICIENT_BUFFER); }
    p = (BYTE *)(((ULONG_PTR)buf + CTXALIGN205 - 1) & ~(ULONG_PTR)(CTXALIGN205 - 1));
    *(DWORD *)(p + CTXFLAGOFF205) = fl;
    *ctx = p;
    return TRUE;
}
REXAPI BOOL WINAPI rex_InitializeContext(PVOID buf, DWORD fl, PVOID *ctx, PDWORD len)
{
    typedef BOOL (WINAPI *P)(PVOID, DWORD, PVOID *, PDWORD); HOST205(P, "InitializeContext");
    return f ? f(buf, fl, ctx, len) : rex_InitializeContext2(buf, fl, ctx, len, 0);
}
/* the parts of a CONTEXT: from, bytes, flag */
#ifdef _WIN64
static const struct { WORD at, n; DWORD fl; } PARTS205[] = {
    { 0x38, 2, 1 }, { 0x42, 2, 1 }, { 0x44, 4, 1 }, { 0x98, 8, 1 }, { 0xF8, 8, 1 },                 /* control: SegCs SegSs EFlags Rsp Rip */
    { 0x78, 0x20, 2 }, { 0xA0, 0x58, 2 },                                                          /* integer */
    { 0x3A, 8, 4 },                                                                                /* segments: Ds Es Fs Gs */
    { 0x34, 4, 8 }, { 0x100, 0x200, 8 },                                                           /* floating point: MxCsr, FltSave */
    { 0x48, 0x30, 0x10 }, { 0, 0, 0 } };
#else
static const struct { WORD at, n; DWORD fl; } PARTS205[] = {
    { 0x04, 0x18, 0x10 }, { 0x1C, 0x70, 8 }, { 0x8C, 0x10, 4 }, { 0x9C, 0x18, 2 }, { 0xB4, 0x18, 1 }, { 0xCC, 0x200, 0x20 }, { 0, 0, 0 } };
#endif
REXAPI BOOL WINAPI rex_CopyContext(PVOID d, DWORD fl, const void *s)
{
    typedef BOOL (WINAPI *P)(PVOID, DWORD, const void *); HOST205(P, "CopyContext"); DWORD df, sf; int i;
    if (f) return f(d, fl, s);
    df = *(DWORD *)((BYTE *)d + CTXFLAGOFF205); sf = *(const DWORD *)((const BYTE *)s + CTXFLAGOFF205);
    if (!(fl & CTXARCH205) || (df & 0x100000 + 0x10000) != CTXARCH205) return no205(ERROR_INVALID_PARAMETER);
    if (fl & 0x40) return no205(ERROR_NOT_SUPPORTED);
    if ((fl & CTXPARTS205) & ~df) return no205(ERROR_MORE_DATA);                     /* the target has no room for a part */
    fl &= sf | ~(DWORD)CTXPARTS205;                                                  /* parts the source does not have are left out */
    for (i = 0; PARTS205[i].n; i++)
        if (fl & PARTS205[i].fl) memcpy((BYTE *)d + PARTS205[i].at, (const BYTE *)s + PARTS205[i].at, PARTS205[i].n);
    *(DWORD *)((BYTE *)d + CTXFLAGOFF205) = (df & ~(DWORD)CTXPARTS205) | fl;
    return TRUE;
}
REXAPI PVOID WINAPI rex_LocateXStateFeature(PVOID c, DWORD id, PDWORD len)
{   /* features 0 and 1 (x87, SSE) are in the CONTEXT itself */
    typedef PVOID (WINAPI *P)(PVOID, DWORD, PDWORD); HOST205(P, "LocateXStateFeature");
    if (f) return f(c, id, len);
    if (!(*(DWORD *)((BYTE *)c + CTXFLAGOFF205) & CTXARCH205)) return NULL;
#ifdef _WIN64
    if (id == 0) { if (len) *len = 0xA0; return (BYTE *)c + 0x100; }
    if (id == 1) { if (len) *len = 0x100; return (BYTE *)c + 0x1A0; }
#else
    if (id == 0) { if (len) *len = 0xA0; return (BYTE *)c + 0xCC; }                  /* ExtendedRegisters: the FXSAVE area */
    if (id == 1) { if (len) *len = 0x80; return (BYTE *)c + 0xCC + 0xA0; }
#endif
    return NULL;
}
REXAPI BOOL WINAPI rex_GetXStateFeaturesMask(PVOID c, ULONGLONG *m)
{
    typedef BOOL (WINAPI *P)(PVOID, ULONGLONG *); HOST205(P, "GetXStateFeaturesMask"); DWORD fl;
    if (f) return f(c, m);
    fl = *(DWORD *)((BYTE *)c + CTXFLAGOFF205);
    if (!(fl & CTXARCH205)) return FALSE;
    *m = (fl & (sizeof(void *) == 8 ? 8 : 0x20)) ? 3 : 0;                            /* XSTATE_MASK_LEGACY */
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetXStateFeaturesMask(PVOID c, ULONGLONG m)
{
    typedef BOOL (WINAPI *P)(PVOID, ULONGLONG); HOST205(P, "SetXStateFeaturesMask"); DWORD *fl;
    if (f) return f(c, m);
    fl = (DWORD *)((BYTE *)c + CTXFLAGOFF205);
    if (!(*fl & CTXARCH205)) return FALSE;
    if (m & 3) *fl |= sizeof(void *) == 8 ? 8 : 0x20;
    return !(m & ~(ULONGLONG)3);                                                     /* (no room for anything newer) */
}

/* ---- what kind of program is this?  a desktop program ------------------------------ */
#define POLICY205(name, v) \
REXAPI LONG WINAPI rex_AppPolicyGet##name(HANDLE tok, int *p) \
{ \
    typedef LONG (WINAPI *P)(HANDLE, int *); HOST205(P, "AppPolicyGet" #name); \
    if (f) return f(tok, p); \
    if (!p) return ERROR_INVALID_PARAMETER; \
    *p = v; \
    return ERROR_SUCCESS; \
}
POLICY205(ProcessTerminationMethod, 0)                                               /* ExitProcess */
POLICY205(ThreadInitializationType, 0)                                               /* none */
POLICY205(ShowDeveloperDiagnostic, 1)                                                /* ShowUI */
POLICY205(WindowingModel, 2)                                                         /* ClassicDesktop */
POLICY205(LifecycleManagement, 0)                                                    /* unmanaged */
POLICY205(MediaFoundationCodecLoading, 0)                                            /* all */
POLICY205(ClrCompat, 0)                                                              /* other */
POLICY205(CreateFileAccess, 0)                                                       /* full */

/* ---- processor sets: one for each processor, none reserved ------------------------- */
typedef struct { DWORD Size, Type, Id; WORD Group; BYTE Logical, Core, Cache, Node, Eff, Flags; DWORD Sched; ULONGLONG Tag; } CPUSET205;
REXAPI BOOL WINAPI rex_GetSystemCpuSetInformation(CPUSET205 *b, ULONG n, PULONG ret, HANDLE h, ULONG fl)
{
    typedef BOOL (WINAPI *P)(CPUSET205 *, ULONG, PULONG, HANDLE, ULONG); HOST205(P, "GetSystemCpuSetInformation"); DWORD i, c = ncpu205();
    if (f) return f(b, n, ret, h, fl);
    if (fl || !ret) return no205(ERROR_INVALID_PARAMETER);
    *ret = 0;
    if (h && !isproc205(h)) return FALSE;
    if (!b && n) return no205(ERROR_NOACCESS);
    *ret = c * 32;
    if (n < c * 32 || !b) return no205(ERROR_INSUFFICIENT_BUFFER);
    memset(b, 0, c * 32);
    for (i = 0; i < c; i++) {
        BYTE *e = (BYTE *)b + 32 * i;                                                /* (the layout: Size Type Id Group ... = 32 bytes) */
        *(DWORD *)e = 32; *(DWORD *)(e + 8) = 0x100 + i;
        e[14] = (BYTE)i; e[15] = (BYTE)i; e[16] = 0;
    }
    return TRUE;
}
static BOOL getsets205(HANDLE h, PULONG ids, ULONG n, PULONG need, int thread)
{   /* no set was chosen */
    (void)ids; (void)n;
    if (!(thread ? isthread205(h) : isproc205(h))) return FALSE;
    if (!need) return no205(ERROR_INVALID_PARAMETER);
    *need = 0;
    return TRUE;
}
static BOOL setsets205(HANDLE h, const ULONG *ids, ULONG n, int thread)
{   /* "all of them" is what the scheduler does; fewer is what it cannot be told */
    DWORD c = ncpu205(), seen = 0; ULONG i;
    if (!(thread ? isthread205(h) : isproc205(h))) return FALSE;
    if (!n) return ids ? no205(ERROR_INVALID_PARAMETER) : TRUE;
    if (!ids) return no205(ERROR_INVALID_PARAMETER);
    for (i = 0; i < n; i++) { if (ids[i] < 0x100 || ids[i] >= 0x100 + c) return no205(ERROR_INVALID_PARAMETER); seen |= 1UL << (ids[i] & 31); }
    return seen == (c >= 32 ? 0xFFFFFFFFUL : (1UL << c) - 1) ? TRUE : no205(ERROR_NOT_SUPPORTED);
}
REXAPI BOOL WINAPI rex_GetProcessDefaultCpuSets(HANDLE h, PULONG ids, ULONG n, PULONG need)
{ typedef BOOL (WINAPI *P)(HANDLE, PULONG, ULONG, PULONG); HOST205(P, "GetProcessDefaultCpuSets"); return f ? f(h, ids, n, need) : getsets205(h, ids, n, need, 0); }
REXAPI BOOL WINAPI rex_GetThreadSelectedCpuSets(HANDLE h, PULONG ids, ULONG n, PULONG need)
{ typedef BOOL (WINAPI *P)(HANDLE, PULONG, ULONG, PULONG); HOST205(P, "GetThreadSelectedCpuSets"); return f ? f(h, ids, n, need) : getsets205(h, ids, n, need, 1); }
REXAPI BOOL WINAPI rex_SetProcessDefaultCpuSets(HANDLE h, const ULONG *ids, ULONG n)
{ typedef BOOL (WINAPI *P)(HANDLE, const ULONG *, ULONG); HOST205(P, "SetProcessDefaultCpuSets"); return f ? f(h, ids, n) : setsets205(h, ids, n, 0); }
REXAPI BOOL WINAPI rex_SetThreadSelectedCpuSets(HANDLE h, const ULONG *ids, ULONG n)
{ typedef BOOL (WINAPI *P)(HANDLE, const ULONG *, ULONG); HOST205(P, "SetThreadSelectedCpuSets"); return f ? f(h, ids, n) : setsets205(h, ids, n, 1); }

/* ---- windows ------------------------------------------------------------------------ */
REXAPI BOOL WINAPI rex_IsTouchWindow(HWND h, PULONG fl)
{   /* RegisterTouchWindow fails without a touch screen: no window is one */
    typedef BOOL (WINAPI *P)(HWND, PULONG); P f = (P)rexl_proc("USER32.DLL", "IsTouchWindow");
    if (f) return f(h, fl);
    if (fl) *fl = 0;
    if (!IsWindow(h)) SetLastError(ERROR_INVALID_WINDOW_HANDLE);
    return FALSE;
}
typedef struct { DWORD cb; HDC dst; const POINT *pt; const SIZE *sz; HDC src; const POINT *spt; COLORREF key; const void *bf; DWORD fl; const RECT *dirty; } ULWI205;
REXAPI BOOL WINAPI rex_UpdateLayeredWindowIndirect(HWND h, const ULWI205 *i)
{
    typedef BOOL (WINAPI *P)(HWND, const ULWI205 *); P f = (P)rexl_proc("USER32.DLL", "UpdateLayeredWindowIndirect");
    if (f) return f(h, i);
    if (!i || i->cb != sizeof *i) return no205(ERROR_INVALID_PARAMETER);
    if ((i->fl & 8) && i->sz) {                                                      /* ULW_EX_NORESIZE */
        RECT r;
        if (!GetWindowRect(h, &r)) return FALSE;
        if (r.right - r.left != i->sz->cx || r.bottom - r.top != i->sz->cy) return no205(1462);      /* ERROR_INCORRECT_SIZE */
    }
    return rex_UpdateLayeredWindow(h, i->dst, (POINT *)i->pt, (SIZE *)i->sz, i->src, (POINT *)i->spt, i->key, (LPVOID)i->bf, i->fl & 7);
}
REXAPI int WINAPI rex_GetAwarenessFromDpiAwarenessContext(HANDLE c)
{
    typedef int (WINAPI *P)(HANDLE); P f = (P)rexl_proc("USER32.DLL", "GetAwarenessFromDpiAwarenessContext"); LONG_PTR v = (LONG_PTR)c;
    if (f) return f(c);
    switch (v) {
    case -1: case -5: return 0;                                                      /* unaware */
    case -2: return 1;                                                               /* of the system's */
    case -3: case -4: return 2;                                                      /* of each monitor's */
    }
    return -1;                                                                       /* DPI_AWARENESS_INVALID */
}

/* ---- shcore: one resolution for all monitors ---------------------------------------- */
#define E_ARG205 ((LONG)0x80070057UL)
static int g_aware205 = -1;                                                          /* not set yet */
REXAPI LONG WINAPI rex_GetDpiForMonitor(HANDLE m, int type, UINT *x, UINT *y)
{
    typedef LONG (WINAPI *P)(HANDLE, int, UINT *, UINT *); P f = (P)rexl_proc("SHCORE.DLL", "GetDpiForMonitor");
    if (f) return f(m, type, x, y);
    if (!m || type < 0 || type > 2 || !x || !y) return E_ARG205;
    *x = *y = rex_GetDpiForSystem();
    return 0;
}
REXAPI LONG WINAPI rex_SetProcessDpiAwareness(int v)
{
    typedef LONG (WINAPI *P)(int); P f = (P)rexl_proc("SHCORE.DLL", "SetProcessDpiAwareness");
    if (f) return f(v);
    if (v < 0 || v > 2) return E_ARG205;
    if (g_aware205 >= 0) return (LONG)0x80070005UL;                                  /* once for a process */
    g_aware205 = v;                                                                  /* (nothing is scaled: a program that is aware sees the truth) */
    return 0;
}
REXAPI LONG WINAPI rex_GetProcessDpiAwareness(HANDLE h, int *v)
{
    typedef LONG (WINAPI *P)(HANDLE, int *); P f = (P)rexl_proc("SHCORE.DLL", "GetProcessDpiAwareness");
    if (f) return f(h, v);
    if (!v) return E_ARG205;
    if (h && h != GetCurrentProcess() && !isproc205(h)) return (LONG)(0x80070000UL | (GetLastError() & 0xFFFF));
    *v = (!h || h == GetCurrentProcess()) && g_aware205 >= 0 ? g_aware205 : 0;
    return 0;
}
static int scale205(UINT dpi)
{
    static const WORD S[] = { 100, 120, 125, 140, 150, 160, 175, 180, 200, 225, 250, 300, 350, 400, 450, 500 }; UINT p = dpi * 100 / 96, i;
    for (i = sizeof S / sizeof S[0]; i-- > 1; ) if (p >= S[i]) return S[i];
    return 100;
}
REXAPI LONG WINAPI rex_GetScaleFactorForMonitor(HANDLE m, int *v)
{
    typedef LONG (WINAPI *P)(HANDLE, int *); P f = (P)rexl_proc("SHCORE.DLL", "GetScaleFactorForMonitor");
    if (f) return f(m, v);
    if (!m || !v) return E_ARG205;
    *v = scale205(rex_GetDpiForSystem());
    return 0;
}
REXAPI int WINAPI rex_GetScaleFactorForDevice(int dev)
{
    typedef int (WINAPI *P)(int); P f = (P)rexl_proc("SHCORE.DLL", "GetScaleFactorForDevice");
    return f ? f(dev) : dev == 0 ? scale205(rex_GetDpiForSystem()) : 100;
}
REXAPI UINT WINAPI rex_GetDpiForShellUIComponent(int c)
{
    typedef UINT (WINAPI *P)(int); P f = (P)rexl_proc("SHCORE.DLL", "GetDpiForShellUIComponent");
    return f ? f(c) : rex_GetDpiForSystem();
}

/* Microsoft's switches for features in testing: every one as it was built, no
 * setting changes them, so nobody has to be told of a change */
REXAPI int WINAPI rex_GetFeatureEnabledState(UINT id, int when) { (void)id; (void)when; return 0; }                    /* FEATURE_ENABLED_STATE_DEFAULT */
REXAPI UINT WINAPI rex_GetFeatureVariant(UINT id, int when, UINT *payload, BOOL *note)
{
    (void)id; (void)when;
    if (payload) *payload = 0;
    if (note) *note = FALSE;
    return 0;
}
REXAPI void WINAPI rex_RecordFeatureUsage(UINT id, UINT kind, UINT more, LPCSTR origin) { (void)id; (void)kind; (void)more; (void)origin; }
REXAPI void WINAPI rex_RecordFeatureError(UINT id, const void *e) { (void)id; (void)e; }
REXAPI void WINAPI rex_SubscribeFeatureStateChangeNotification(HANDLE *sub, PVOID fn, PVOID ctx) { (void)fn; (void)ctx; if (sub) *sub = NULL; }
REXAPI void WINAPI rex_UnsubscribeFeatureStateChangeNotification(HANDLE sub) { (void)sub; }

/* ---- bcryptprimitives --------------------------------------------------------------- */
REXAPI BOOL WINAPI rex_ProcessPrng(PBYTE b, SIZE_T n)
{
    typedef BOOL (WINAPI *P)(PBYTE, SIZE_T); P f = (P)rexl_proc("BCRYPTPRIMITIVES.DLL", "ProcessPrng");
    if (f) return f(b, n);
    while (n) {
        ULONG k = n > 0x10000 ? 0x10000 : (ULONG)n;
        if (!rex_SystemFunction036(b, k)) return FALSE;
        b += k; n -= k;
    }
    return TRUE;
}
