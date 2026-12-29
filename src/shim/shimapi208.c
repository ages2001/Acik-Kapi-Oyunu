/*
 * shimapi208.c - RetroExtender shim, batch 208: functions that only answered a
 * constant until now
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Found by a look through REXSHIM for functions whose whole body was one
 * "return", ranked with the program corpus (docs/CORPUS.md): most modern
 * programs use one or the other.
 *
 *   kernel32  FlsAlloc FlsFree FlsGetValue FlsSetValue: with callbacks (the C run
 *             times since Visual C++ 2005 free what belongs to a thread in
 *             them), 1024 numbers, one TLS slot for all of them (an old
 *             Windows has 64)
 *             IsDebuggerPresent; Get / SetProcessAffinityMask, heap locks, checks
 *             and HeapCompact from the kernel; SetThreadDescription GetThreadDescription;
 *             GetSystemTimeAdjustment as measured; HeapSetInformation,
 *             Set / Get...DEPPolicy, Wer(Un)RegisterRuntimeExceptionModule,
 *             Register / UnregisterApplicationRestart and ...RecoveryCallback say
 *             that there is no such thing; GetUser / SystemDefaultUILanguage: the
 *             language of the system's texts, not of the country set
 *   user32    MonitorFromPoint MonitorFromRect MonitorFromWindow: "none" where
 *             asked for; touch and gesture handles; Register / Unregister
 *             PowerSettingNotification, ...SuspendResumeNotification
 *   powrprof  PowerSettingRegisterNotification ...: tell the state at once and
 *             every change of the power source
 *   dwmapi    what Windows Vista and 7 answer without composition
 *   uxtheme   GetThemeSysFont GetThemeSysBool GetThemeSysInt without a theme
 *   shell32   Get / SetCurrentProcessExplicitAppUserModelID,
 *             SHQueryUserNotificationState (a program over the whole screen)
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define K208(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)
#define E_ARG208   ((LONG)0x80070057UL)
#define E_NONE208  ((LONG)0x80070078UL)                       /* ERROR_CALL_NOT_IMPLEMENTED */

typedef LONG (WINAPI *PQI208)(HANDLE, int, PVOID, ULONG, PULONG);
ULONG WINAPI rex_RtlNtStatusToDosError(LONG st);
LPVOID WINAPI rex_CoTaskMemAlloc(SIZE_T n);
BOOL WINAPI rex_SystemParametersInfoW(UINT a, UINT par, PVOID pv, UINT ini);
BOOL WINAPI rex_GetSystemPowerStatus(LPSYSTEM_POWER_STATUS s);
LONG WINAPI rex_NtQueryTimerResolution(PULONG coarse, PULONG fine, PULONG now);           /* shimapi206.c */
BOOL WINAPI rex_QueueUserWorkItem(LPTHREAD_START_ROUTINE fn, PVOID ctx, ULONG fl);        /* shimapi201.c */

static BOOL no208(DWORD e) { SetLastError(e); return FALSE; }
static int nine208(void) { return (GetVersion() & 0x80000000UL) != 0; }
static FARPROC nt208(const char *fn) { return nine208() ? NULL : rexl_proc("NTDLL.DLL", fn); }
static BOOL st208(LONG st) { if (st >= 0) return TRUE; SetLastError(rex_RtlNtStatusToDosError(st)); return FALSE; }

/* ======================================================================== */
/*  Fibre-local storage                                                     */
/* ======================================================================== */
#define FLSMAX208 1024
#define FLSOUT208 0xFFFFFFFFUL
typedef void (WINAPI *PFLS208)(PVOID);
typedef struct THR208 { struct THR208 *next, *prev; const void *fiber; DWORD n; PVOID *v; } THR208;
static struct { PFLS208 cb; HMODULE m; DWORD stamp; BYTE used; } g_f208[FLSMAX208];
static CRITICAL_SECTION g_fcs208; static LONG g_fci208; static volatile DWORD g_fsl208 = FLSOUT208;
static THR208 g_fall208 = { NULL, NULL, NULL, 0, NULL };                              /* every thread's and fibre's values */

/* A DLL whose start ended in an exception is unmapped without being told, and its number stays: the next thread to end called
 * into nothing (measured on NT 3.1 with a custom action of Office 2007's setup).  So a callback counts only while the very
 * module it is in is there. */
static HMODULE mod208(PFLS208 cb, DWORD *stamp)
{
    MEMORY_BASIC_INFORMATION mi; BYTE *b;
    *stamp = 0;
    if (!cb || !VirtualQuery((LPCVOID)(ULONG_PTR)cb, &mi, sizeof mi) || mi.State != MEM_COMMIT) return NULL;
    b = (BYTE *)mi.AllocationBase;
    if (!IsBadReadPtr(b, 0x40) && *(WORD *)b == IMAGE_DOS_SIGNATURE) *stamp = ((IMAGE_NT_HEADERS *)(b + *(LONG *)(b + 0x3C)))->FileHeader.TimeDateStamp;
    return (HMODULE)b;
}
static int here208(DWORD i)
{
    DWORD st; HMODULE m = mod208(g_f208[i].cb, &st);
    return m && m == g_f208[i].m && st == g_f208[i].stamp;
}

/* The Universal C Runtime makes a thread's data when the thread begins, under
 * the loader's lock, and takes its own lock of the locale for it.  A thread
 * that has that one (setlocale) and looks for a function of the system waits
 * for the loader's lock on these systems: neither goes on (the newest Windows
 * Calculator on NT 3.1, now and then).  The runtime makes the data when it is
 * first needed as well, and gives it back through FlsAlloc's callback, so it
 * is not told of threads at all. */
PVOID rexsh_entry_instead(HMODULE m, PVOID fn);
typedef BOOL (WINAPI *PENT208)(HMODULE, DWORD, LPVOID);
static PENT208 g_crt208;
static BOOL WINAPI crt208(HMODULE m, DWORD why, LPVOID r) { return why == DLL_THREAD_ATTACH || why == DLL_THREAD_DETACH ? TRUE : g_crt208(m, why, r); }
static void quiet208(HMODULE m)
{
    const BYTE *b = (const BYTE *)m; DWORD d; PENT208 was; if (!m || g_crt208 || b[0] != 'M' || b[1] != 'Z') return;
    b += *(const DWORD *)(b + 0x3C); if (*(const WORD *)(b + 24) != 0x10B || (d = *(const DWORD *)(b + 24 + 96)) == 0 || (d = *(const DWORD *)((const BYTE *)m + d + 12)) == 0) return;
    if (lstrcmpiA((const char *)m + d, "ucrtbase.dll")) return; g_crt208 = (PENT208)((BYTE *)m + *(const DWORD *)(b + 24 + 16)); was = (PENT208)rexsh_entry_instead(m, (PVOID)crt208); if (was) g_crt208 = was; else g_crt208 = NULL;
}
REXAPI DWORD WINAPI rex_FlsAlloc(PVOID cb)
{
    DWORD i;
    rexl_cs_once(&g_fci208, &g_fcs208);
    EnterCriticalSection(&g_fcs208);
    if (g_fsl208 == FLSOUT208) g_fsl208 = TlsAlloc();
    for (i = 1; i < FLSMAX208 && g_f208[i].used; i++) ;                              /* (0 is never given out, as since Windows Vista) */
    if (g_fsl208 == FLSOUT208 || i == FLSMAX208) { i = FLSOUT208; SetLastError(ERROR_NO_MORE_ITEMS); }
    else { g_f208[i].used = 1; g_f208[i].cb = (PFLS208)cb; g_f208[i].m = mod208((PFLS208)cb, &g_f208[i].stamp); }
    LeaveCriticalSection(&g_fcs208);
    if (cb && i != FLSOUT208) quiet208(g_f208[i].m);
    return i;
}
REXAPI PVOID WINAPI rex_FlsGetValue(DWORD i)
{
    THR208 *t;
    if (!i || i >= FLSMAX208 || g_fsl208 == FLSOUT208) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    t = (THR208 *)TlsGetValue(g_fsl208);                                             /* (success: the last error is 0) */
    return t && i < t->n ? t->v[i] : NULL;
}
REXAPI BOOL WINAPI rex_FlsSetValue(DWORD i, PVOID v)
{
    THR208 *t; PVOID *n; DWORD k; DWORD e = GetLastError();
    if (!i || i >= FLSMAX208 || !g_f208[i].used) return no208(ERROR_INVALID_PARAMETER);
    t = (THR208 *)TlsGetValue(g_fsl208);
    SetLastError(e);
    if (!t || i >= t->n) {
        if (!v) return TRUE;
        if (!t) {
            t = (THR208 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *t);
            if (!t) return no208(ERROR_NOT_ENOUGH_MEMORY);
            EnterCriticalSection(&g_fcs208);
            t->next = g_fall208.next; t->prev = &g_fall208; if (t->next) t->next->prev = t; g_fall208.next = t;
            LeaveCriticalSection(&g_fcs208);
            TlsSetValue(g_fsl208, t);
        }
        k = i < 32 ? 32 : (i | 127) + 1;
        n = (PVOID *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, k * sizeof(PVOID));
        if (!n) return no208(ERROR_NOT_ENOUGH_MEMORY);
        EnterCriticalSection(&g_fcs208);                                             /* (FlsFree of another thread looks at it) */
        if (t->v) { memcpy(n, t->v, t->n * sizeof(PVOID)); HeapFree(GetProcessHeap(), 0, t->v); }
        t->v = n; t->n = k;
        LeaveCriticalSection(&g_fcs208);
    }
    t->v[i] = v;
    return TRUE;
}
REXAPI BOOL WINAPI rex_FlsFree(DWORD i)
{   /* what any thread still keeps under the number goes to the callback first */
    THR208 *t; PFLS208 cb; PVOID v;
    if (!i || i >= FLSMAX208 || !g_f208[i].used) return no208(ERROR_INVALID_PARAMETER);
    for (;;) {
        EnterCriticalSection(&g_fcs208);
        cb = g_f208[i].cb; v = NULL;
        for (t = g_fall208.next; t && !v; t = t->next) if (i < t->n && t->v[i]) { v = t->v[i]; t->v[i] = NULL; }
        if (!v) { g_f208[i].used = 0; g_f208[i].cb = NULL; }
        LeaveCriticalSection(&g_fcs208);
        if (!v) return TRUE;
        if (cb) cb(v);
    }
}
static void end208(THR208 *t)                                                        /* the values of a thread or fibre that is gone */
{
    DWORD i; PVOID v; PFLS208 cb;
    for (i = 1; i < t->n; i++) {
        if ((v = t->v[i]) == NULL) continue;
        cb = g_f208[i].used ? g_f208[i].cb : NULL;
        if (cb && here208(i)) cb(v);                                                 /* (FlsGetValue still gives the value in there: .NET Native's runtime asks) */
        if (i < t->n) t->v[i] = NULL;
    }
    EnterCriticalSection(&g_fcs208);
    t->prev->next = t->next; if (t->next) t->next->prev = t->prev;
    LeaveCriticalSection(&g_fcs208);
    if (t->v) HeapFree(GetProcessHeap(), 0, t->v);
    HeapFree(GetProcessHeap(), 0, t);
}
/* REXSHIM's DllMain: a thread ends */
void rexsh_fls_thread(void)
{
    THR208 *t;
    if (g_fsl208 == FLSOUT208) return;
    t = (THR208 *)TlsGetValue(g_fsl208);
    if (!t) return;
    end208(t);
    TlsSetValue(g_fsl208, NULL);
}
/* Windows does this before it takes the lock of the loader: a callback that waits for a lock of the C runtime, whose owner
 * loads a DLL, would wait for ever under it (the newest Windows Calculator did on NT 3.1) */
REXAPI void WINAPI rex_ExitThread(DWORD code) { rexsh_fls_thread(); ExitThread(code); }
typedef struct { LPTHREAD_START_ROUTINE fn; LPVOID arg; } BG208;
/* Windows' own thread start finds its frame by EBP again: a thread function that leaves its argument on the stack (cdecl) or changes
 * EBX, ESI, EDI does no harm there, so it must do none here (Firefox 13 on Windows 98 returned into nowhere) */
#if defined(__WATCOMC__) && defined(__386__)
DWORD call208(LPTHREAD_START_ROUTINE fn, LPVOID arg);
#pragma aux call208 = "push ebp" "mov ebp,esp" "push eax" "call edx" "mov esp,ebp" "pop ebp" __parm [__edx] [__eax] __value [__eax] __modify [__ebx __ecx __edx __esi __edi];
#else
#define call208(fn, arg) (fn)(arg)
#endif
static DWORD WINAPI begin208(LPVOID p) { BG208 b = *(BG208 *)p; DWORD r; HeapFree(GetProcessHeap(), 0, p); r = call208(b.fn, b.arg); rexsh_fls_thread(); return r; }
/* for REXCORE's CreateThread: a thread that only returns from its function; nothing is changed when nobody keeps anything for threads */
LPTHREAD_START_ROUTINE WINAPI rex_ThreadWrap(LPTHREAD_START_ROUTINE fn, LPVOID *arg)
{ BG208 *b; if (g_fsl208 == FLSOUT208 || !fn || (b = (BG208 *)HeapAlloc(GetProcessHeap(), 0, sizeof *b)) == NULL) return fn; b->fn = fn; b->arg = *arg; *arg = b; return begin208; }
void WINAPI rex_FlsThreadEnd(void) { rexsh_fls_thread(); }                         /* exported for REXCORE: before the DLLs are told (rexcore.c, fls_first) */
/* the fibres of shimapi13.c (systems without their own) */
void rexsh_fls_switch(const void *from, const void *to)
{
    THR208 *t;
    if (g_fsl208 == FLSOUT208) return;
    t = (THR208 *)TlsGetValue(g_fsl208);
    if (t) t->fiber = from;
    EnterCriticalSection(&g_fcs208);
    for (t = g_fall208.next; t && t->fiber != to; t = t->next) ;
    if (t) t->fiber = NULL;
    LeaveCriticalSection(&g_fcs208);
    TlsSetValue(g_fsl208, t);
}
void rexsh_fls_fiber_gone(const void *fiber)
{
    THR208 *t;
    if (g_fsl208 == FLSOUT208 || !fiber) return;
    EnterCriticalSection(&g_fcs208);
    for (t = g_fall208.next; t && t->fiber != fiber; t = t->next) ;
    LeaveCriticalSection(&g_fcs208);
    if (t) end208(t);
}

/* ======================================================================== */
/*  kernel32                                                                */
/* ======================================================================== */
REXAPI BOOL WINAPI rex_IsDebuggerPresent(void)
{
    typedef BOOL (WINAPI *P)(void); K208(P, "IsDebuggerPresent"); PQI208 q; DWORD_PTR port = 0; ULONG n;
    if (f) return f();
    q = (PQI208)nt208("NtQueryInformationProcess");                                  /* ProcessDebugPort.  (Windows 95 does not tell) */
    return q && q(GetCurrentProcess(), 7, &port, sizeof port, &n) >= 0 && port;
}
REXAPI BOOL WINAPI rex_GetProcessAffinityMask(HANDLE h, PDWORD_PTR p, PDWORD_PTR s)
{
    typedef BOOL (WINAPI *P)(HANDLE, PDWORD_PTR, PDWORD_PTR); K208(P, "GetProcessAffinityMask"); PQI208 q; DWORD_PTR b[8]; ULONG n; SYSTEM_INFO si; DWORD x;
    if (f) return f(h, p, s);
    GetSystemInfo(&si);
    memset(b, 0, sizeof b);
    q = (PQI208)nt208("NtQueryInformationProcess");
    if (q) { if (!st208(q(h, 0, b, 6 * sizeof(DWORD_PTR), &n))) return FALSE; }      /* ProcessBasicInformation: status, PEB, processors */
    else if (h != GetCurrentProcess() && !GetExitCodeProcess(h, &x)) return FALSE;
    if (p) *p = b[2] ? b[2] : (DWORD_PTR)si.dwActiveProcessorMask;
    if (s) *s = (DWORD_PTR)si.dwActiveProcessorMask;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetProcessAffinityMask(HANDLE h, DWORD_PTR m)
{
    typedef BOOL (WINAPI *P)(HANDLE, DWORD_PTR); typedef LONG (WINAPI *PS)(HANDLE, int, PVOID, ULONG); K208(P, "SetProcessAffinityMask"); SYSTEM_INFO si; DWORD x; PS s; LONG st;
    if (f) return f(h, m);
    if (h != GetCurrentProcess() && !GetExitCodeProcess(h, &x)) return FALSE;
    GetSystemInfo(&si);
    if (!m || (m & ~(DWORD_PTR)si.dwActiveProcessorMask)) return no208(ERROR_INVALID_PARAMETER);
    s = (PS)nt208("NtSetInformationProcess");
    st = s ? s(h, 21, &m, sizeof m) : -1;                                            /* ProcessAffinityMask: not in Windows NT 3.1 */
    if (st >= 0 || m == (DWORD_PTR)si.dwActiveProcessorMask) return TRUE;            /* (all of them is what a process has) */
    return s ? st208(st) : no208(ERROR_NOT_SUPPORTED);
}
/* A heap kept to oneself.  Windows NT 3.1 has the native functions, but they
 * answer nothing (NTDLL 3.10.528: they look for the mark of a heap, 16 bytes
 * into it, and do nothing without). */
static int old208(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) < 50; }
static BOOL lock208(HANDLE h, const char *win, const char *nt)
{
    typedef BOOL (WINAPI *P)(HANDLE); typedef BOOLEAN (WINAPI *PN)(HANDLE); P f = (P)rexl_proc("KERNEL32.DLL", win); PN n = (PN)nt208(nt); BOOLEAN r;
    if (f) return f(h);
    if (!n) return no208(ERROR_CALL_NOT_IMPLEMENTED);
    r = n(h);
    if (old208()) r = (BOOLEAN)(!IsBadReadPtr(h, 0x40) && *(DWORD *)((BYTE *)h + 0x10) == 0xEEFFEEFFUL);
    return r ? TRUE : no208(ERROR_INVALID_HANDLE);
}
REXAPI BOOL WINAPI rex_HeapLock(HANDLE h) { return lock208(h, "HeapLock", "RtlLockHeap"); }
REXAPI BOOL WINAPI rex_HeapUnlock(HANDLE h) { return lock208(h, "HeapUnlock", "RtlUnlockHeap"); }
REXAPI SIZE_T WINAPI rex_HeapCompact(HANDLE h, DWORD fl)
{   /* the largest free block */
    typedef SIZE_T (WINAPI *P)(HANDLE, DWORD); K208(P, "HeapCompact"); P n = (P)nt208("RtlCompactHeap");
    if (f) return f(h, fl);
    if (n) return n(h, fl & 1);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}
REXAPI BOOL WINAPI rex_HeapValidate(HANDLE h, DWORD fl, LPCVOID p)
{   /* NT 3.1's looks at the whole heap and takes nothing but its handle (ret 4) */
    typedef BOOL (WINAPI *P)(HANDLE, DWORD, LPCVOID); typedef BOOLEAN (WINAPI *PN)(HANDLE); K208(P, "HeapValidate"); PN n; MEMORY_BASIC_INFORMATION mi;
    if (f) return f(h, fl, p);
    if (p && (VirtualQuery(p, &mi, sizeof mi) != sizeof mi || mi.State != MEM_COMMIT)) return FALSE;
    n = (PN)nt208("RtlValidateHeap");
    return n && old208() ? n(h) != 0 : TRUE;
}
REXAPI BOOL WINAPI rex_HeapSetInformation(HANDLE h, int cls, PVOID info, SIZE_T len)
{
    typedef BOOL (WINAPI *P)(HANDLE, int, PVOID, SIZE_T); K208(P, "HeapSetInformation");
    if (f) return f(h, cls, info, len);
    if (cls == 0) {                                                                  /* HeapCompatibilityInformation */
        if (!info || len < sizeof(ULONG)) return no208(ERROR_BAD_LENGTH);
        return *(ULONG *)info == 0 ? TRUE : no208(ERROR_GEN_FAILURE);                /* 0 the plain heap; 1, 2: lists and small blocks of XP and Vista */
    }
    return no208(ERROR_INVALID_PARAMETER);                                           /* 1 "end the program when it is damaged": XP SP3 */
}
REXAPI BOOL WINAPI rex_SetProcessDEPPolicy(DWORD fl)
{
    typedef BOOL (WINAPI *P)(DWORD); K208(P, "SetProcessDEPPolicy");
    if (f) return f(fl);
    return fl & 1 ? no208(ERROR_NOT_SUPPORTED) : TRUE;                               /* (off is what it is) */
}
REXAPI BOOL WINAPI rex_GetProcessDEPPolicy(HANDLE h, LPDWORD fl, PBOOL perm)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPDWORD, PBOOL); K208(P, "GetProcessDEPPolicy"); DWORD x;
    if (f) return f(h, fl, perm);
    if (h != GetCurrentProcess() && !GetExitCodeProcess(h, &x)) return FALSE;
    if (fl) *fl = 0;
    if (perm) *perm = FALSE;
    return TRUE;
}
REXAPI BOOL WINAPI rex_GetSystemTimeAdjustment(PDWORD a, PDWORD i, PBOOL off)
{   /* the system adds one clock tick at every clock tick */
    typedef BOOL (WINAPI *P)(PDWORD, PDWORD, PBOOL); K208(P, "GetSystemTimeAdjustment"); ULONG c, d, t = 0;
    if (f && !nine208()) return f(a, i, off);
    if (!a || !i || !off) return no208(ERROR_NOACCESS);
    rex_NtQueryTimerResolution(&c, &d, &t);
    *a = *i = t; *off = TRUE;
    return TRUE;
}

/* ---- names of threads ----------------------------------------------------- */
typedef struct DESC208 { struct DESC208 *next; DWORD tid; WCHAR s[1]; } DESC208;
static DESC208 *g_d208;
static DWORD tid208(HANDLE h)                                                        /* 0: not to be found out, the error is set */
{
    DWORD_PTR b[8]; ULONG n; PQI208 q;
    if (h == GetCurrentThread()) return GetCurrentThreadId();
    q = (PQI208)nt208("NtQueryInformationThread"); memset(b, 0, sizeof b);
    if (!q) { DWORD x; if (GetExitCodeThread(h, &x)) SetLastError(ERROR_NOT_SUPPORTED); return 0; }
    return st208(q(h, 0, b, sizeof(void *) == 8 ? 48 : 28, &n)) ? (DWORD)b[3] : 0;
}
static void drop208(DWORD tid)
{
    DESC208 **p, *d;
    for (p = &g_d208; (d = *p) != NULL; p = &d->next) if (d->tid == tid) { *p = d->next; HeapFree(GetProcessHeap(), 0, d); return; }
}
void rexsh_desc_thread(void)                                                         /* DllMain: a thread ends */
{
    if (!g_d208) return;
    EnterCriticalSection(&g_fcs208); drop208(GetCurrentThreadId()); LeaveCriticalSection(&g_fcs208);
}
LONG rexsh_desc_put(DWORD tid, const WCHAR *s, int n)                                /* n characters, 0: no name; -> a status (NtSetInformationThread, shimapi232.c) */
{
    DESC208 *d = n ? (DESC208 *)HeapAlloc(GetProcessHeap(), 0, sizeof *d + (size_t)n * sizeof(WCHAR)) : NULL;
    if (n && !d) return (LONG)0xC0000017L;
    if (d) { d->tid = tid; memcpy(d->s, s, (size_t)n * sizeof(WCHAR)); d->s[n] = 0; }
    rexl_cs_once(&g_fci208, &g_fcs208);
    EnterCriticalSection(&g_fcs208);
    drop208(tid);
    if (d) { d->next = g_d208; g_d208 = d; }
    LeaveCriticalSection(&g_fcs208);
    return 0;
}
int rexsh_desc_get(DWORD tid, WCHAR *out, int cch)                                    /* its length; at most cch characters of it, no zero behind them */
{
    DESC208 *d; int n = 0;
    rexl_cs_once(&g_fci208, &g_fcs208);
    EnterCriticalSection(&g_fcs208);
    for (d = g_d208; d && d->tid != tid; d = d->next) ;
    if (d) { n = lstrlenW(d->s); if (out) memcpy(out, d->s, (size_t)(n < cch ? n : cch) * sizeof(WCHAR)); }
    LeaveCriticalSection(&g_fcs208);
    return n;
}
REXAPI LONG WINAPI rex_SetThreadDescription(HANDLE t, PCWSTR s)
{
    typedef LONG (WINAPI *P)(HANDLE, PCWSTR); K208(P, "SetThreadDescription"); DWORD id;
    if (f) return f(t, s);
    id = tid208(t); if (!id) return (LONG)(0x80070000UL | (GetLastError() & 0xFFFF));
    return rexsh_desc_put(id, s, s ? lstrlenW(s) : 0) < 0 ? (LONG)0x8007000EUL : 0x10000000L;                          /* (what NtSetInformationThread's success becomes: HRESULT_FROM_NT(0)) */
}
REXAPI LONG WINAPI rex_GetThreadDescription(HANDLE t, PWSTR *out)
{   /* the caller frees it with LocalFree */
    typedef LONG (WINAPI *P)(HANDLE, PWSTR *); K208(P, "GetThreadDescription"); DWORD id; DESC208 *d; PWSTR r;
    if (f) return f(t, out);
    if (!out) return E_ARG208;
    *out = NULL;
    id = tid208(t); if (!id) return (LONG)(0x80070000UL | (GetLastError() & 0xFFFF));
    rexl_cs_once(&g_fci208, &g_fcs208);
    EnterCriticalSection(&g_fcs208);
    for (d = g_d208; d && d->tid != id; d = d->next) ;
    r = (PWSTR)LocalAlloc(LMEM_FIXED, ((size_t)(d ? lstrlenW(d->s) : 0) + 1) * sizeof(WCHAR));
    if (r) { if (d) lstrcpyW(r, d->s); else r[0] = 0; }
    LeaveCriticalSection(&g_fcs208);
    *out = r;
    return r ? 0x10000000L : (LONG)0x8007000EUL;
}

/* ---- error reporting and restart: nobody would do it ---------------------- */
#define NOT208(name, args, call) REXAPI LONG WINAPI rex_##name args { typedef LONG (WINAPI *P) args; K208(P, #name); return f ? f call : E_NONE208; }
/* a DLL that error reporting would ask about a crash of this process: noted as Windows 7 does when error reporting is
 * switched off - nobody asks on these systems.  (.NET 4 ends with "CLR error: 80004005" when it is told no.) */
static struct { PVOID ctx; WCHAR dll[MAX_PATH]; } g_wer208[16]; static int g_nwer208;
static int wer208(PCWSTR dll, PVOID ctx)
{
    int i; for (i = 0; i < g_nwer208; i++) if (g_wer208[i].ctx == ctx && !lstrcmpiW(g_wer208[i].dll, dll)) return i;
    return -1;
}
static LONG wereg208(PCWSTR dll, PVOID ctx, int put)
{
    LONG r = 0; int i;
    if (!dll || !dll[0]) return E_ARG208;
    rexl_cs_once(&g_fci208, &g_fcs208); EnterCriticalSection(&g_fcs208);
    i = wer208(dll, ctx);
    if (put) {
        if (g_nwer208 == 16) r = (LONG)0x8007007AUL;                                      /* (Windows' limit and its answer) */
        else if (lstrlenW(dll) >= MAX_PATH) r = E_ARG208;
        else if (i < 0) { lstrcpyW(g_wer208[g_nwer208].dll, dll); g_wer208[g_nwer208++].ctx = ctx; }
    } else if (i < 0) r = (LONG)0x80070490UL;                                             /* ERROR_NOT_FOUND */
    else g_wer208[i] = g_wer208[--g_nwer208];
    LeaveCriticalSection(&g_fcs208);
    return r;
}
REXAPI LONG WINAPI rex_WerRegisterRuntimeExceptionModule(PCWSTR dll, PVOID ctx)
{ typedef LONG (WINAPI *P)(PCWSTR, PVOID); K208(P, "WerRegisterRuntimeExceptionModule"); return f ? f(dll, ctx) : wereg208(dll, ctx, 1); }
REXAPI LONG WINAPI rex_WerUnregisterRuntimeExceptionModule(PCWSTR dll, PVOID ctx)
{ typedef LONG (WINAPI *P)(PCWSTR, PVOID); K208(P, "WerUnregisterRuntimeExceptionModule"); return f ? f(dll, ctx) : wereg208(dll, ctx, 0); }
NOT208(RegisterApplicationRestart, (PCWSTR cmd, DWORD fl), (cmd, fl))
NOT208(RegisterApplicationRecoveryCallback, (PVOID cb, PVOID p, DWORD i, DWORD fl), (cb, p, i, fl))
REXAPI LONG WINAPI rex_UnregisterApplicationRestart(void)
{ typedef LONG (WINAPI *P)(void); K208(P, "UnregisterApplicationRestart"); return f ? f() : (LONG)0x80070490UL; }        /* ERROR_NOT_FOUND: none was registered */

/* ---- the language of the system's texts ----------------------------------- */
static BOOL CALLBACK lang208(HMODULE m, LPCSTR t, LPCSTR n, WORD l, LONG_PTR p) { (void)m; (void)t; (void)n; if (PRIMARYLANGID(l) != LANG_NEUTRAL) { *(WORD *)p = l; return FALSE; } return TRUE; }
static BOOL CALLBACK name208(HMODULE m, LPCSTR t, LPSTR n, LONG_PTR p) { EnumResourceLanguagesA(m, t, n, (ENUMRESLANGPROCA)lang208, p); return !*(WORD *)p; }
static LANGID ui208(void)
{
    static LANGID g; WORD l = 0; HKEY k; char b[16]; DWORD n = sizeof b, ty; int i;
    if (g) return g;
    if (nine208() && !RegOpenKeyExA(HKEY_CURRENT_USER, "Control Panel\\Desktop\\ResourceLocale", 0, KEY_READ, &k)) {     /* "00000409" */
        if (!RegQueryValueExA(k, "", NULL, &ty, (LPBYTE)b, &n) && ty == REG_SZ)
            for (i = 0; b[i]; i++) l = (WORD)(l * 16 + (b[i] <= '9' ? b[i] - '0' : (b[i] | 32) - 'a' + 10));
        RegCloseKey(k);
    }
    if (!l) EnumResourceNamesA(GetModuleHandleA("USER32.DLL"), (LPCSTR)6 /* RT_STRING */, (ENUMRESNAMEPROCA)name208, (LONG_PTR)&l);
    if (!l) EnumResourceNamesA(GetModuleHandleA("KERNEL32.DLL"), (LPCSTR)16 /* RT_VERSION */, (ENUMRESNAMEPROCA)name208, (LONG_PTR)&l);
    return g = l ? l : GetSystemDefaultLangID();
}
REXAPI LANGID WINAPI rex_GetSystemDefaultUILanguage(void) { typedef LANGID (WINAPI *P)(void); K208(P, "GetSystemDefaultUILanguage"); return f ? f() : ui208(); }
REXAPI LANGID WINAPI rex_GetUserDefaultUILanguage(void) { typedef LANGID (WINAPI *P)(void); K208(P, "GetUserDefaultUILanguage"); return f ? f() : ui208(); }

/* ======================================================================== */
/*  user32: one monitor                                                     */
/* ======================================================================== */
#define MON208 ((HANDLE)(ULONG_PTR)0x00010001)                                         /* REX_PRIMARY_MONITOR of shimapi.c */
static HANDLE mon208(const RECT *r, DWORD fl)
{
    int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN), on = r != NULL && r->left < w && r->top < h && r->right > 0 && r->bottom > 0;
    if (fl > 2) { SetLastError(ERROR_INVALID_FLAGS); return NULL; }
    return on || fl ? MON208 : NULL;                                                 /* MONITOR_DEFAULTTONULL 0 */
}
REXAPI HANDLE WINAPI rex_MonitorFromPoint(POINT pt, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(POINT, DWORD); P f = (P)rexl_proc("USER32.DLL", "MonitorFromPoint"); RECT r;
    if (f) return f(pt, fl);
    r.left = pt.x; r.top = pt.y; r.right = pt.x + 1; r.bottom = pt.y + 1;
    return mon208(&r, fl);
}
REXAPI HANDLE WINAPI rex_MonitorFromRect(LPCRECT p, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(LPCRECT, DWORD); P f = (P)rexl_proc("USER32.DLL", "MonitorFromRect"); RECT r;
    if (f) return f(p, fl);
    r = *p;
    if (r.right <= r.left || r.bottom <= r.top) { r.right = r.left + 1; r.bottom = r.top + 1; }        /* (an empty one counts as its corner) */
    return mon208(&r, fl);
}
REXAPI HANDLE WINAPI rex_MonitorFromWindow(HWND h, DWORD fl)
{
    typedef HANDLE (WINAPI *P)(HWND, DWORD); P f = (P)rexl_proc("USER32.DLL", "MonitorFromWindow"); RECT r; WINDOWPLACEMENT wp;
    if (f) return f(h, fl);
    if (!h || !IsWindow(h)) { if (h) SetLastError(ERROR_INVALID_WINDOW_HANDLE); return fl == 1 || fl == 2 ? MON208 : NULL; }
    if (IsIconic(h)) { wp.length = sizeof wp; if (GetWindowPlacement(h, &wp)) return mon208(&wp.rcNormalPosition, fl); }
    return GetWindowRect(h, &r) ? mon208(&r, fl) : fl ? MON208 : NULL;
}
/* no touch screen: no handle of one is right */
REXAPI BOOL WINAPI rex_CloseTouchInputHandle(HANDLE h) { typedef BOOL (WINAPI *P)(HANDLE); P f = (P)rexl_proc("USER32.DLL", "CloseTouchInputHandle"); return f ? f(h) : no208(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_CloseGestureInfoHandle(HANDLE h) { typedef BOOL (WINAPI *P)(HANDLE); P f = (P)rexl_proc("USER32.DLL", "CloseGestureInfoHandle"); return f ? f(h) : no208(ERROR_INVALID_HANDLE); }
REXAPI BOOL WINAPI rex_UnregisterTouchWindow(HWND h) { typedef BOOL (WINAPI *P)(HWND); P f = (P)rexl_proc("USER32.DLL", "UnregisterTouchWindow"); return f ? f(h) : IsWindow(h) ? TRUE : no208(ERROR_INVALID_WINDOW_HANDLE); }

/* ======================================================================== */
/*  Power settings: the state now, and every change                         */
/* ======================================================================== */
/* Windows tells who registers the value a setting has at once.  What can change
 * on these systems is the power source and the battery (a laptop with APM or
 * ACPI): looked at every ten seconds while somebody listens and there is a
 * battery. */
typedef struct { GUID g; DWORD n; DWORD v[4]; } PSET208;                             /* POWERBROADCAST_SETTING */
typedef struct REG208 { struct REG208 *next; DWORD magic; GUID g; int kind; HANDLE to; PVOID cb, ctx; DWORD last; int posted; PSET208 out[4]; } REG208;
#define MAGIC208 0x57525052UL
static REG208 *g_r208; static HANDLE g_rthr208;
static const GUID G_AC   = { 0x5D3E9A59, 0xE9D5, 0x4B00, { 0xA6, 0xBD, 0xFF, 0x34, 0xFF, 0x51, 0x65, 0x48 } };
static const GUID G_BATT = { 0xA7AD8041, 0xB45A, 0x4CAE, { 0x87, 0xA3, 0xEE, 0xCB, 0xB4, 0x68, 0xA9, 0xE1 } };
static const GUID G_MON  = { 0x02731015, 0x4510, 0x4526, { 0x99, 0xE6, 0xE5, 0xA1, 0x7E, 0xBD, 0x1A, 0xEA } };
static const GUID G_CONS = { 0x6FE69556, 0x704A, 0x47A0, { 0x8F, 0x24, 0xC2, 0x8D, 0x93, 0x6F, 0xDA, 0x47 } };
static const GUID G_SESS = { 0x2B84C20E, 0xAD23, 0x4DDF, { 0x93, 0xDB, 0x05, 0xFF, 0xBD, 0x7E, 0xFC, 0xA5 } };
static const GUID G_PRES = { 0x3C0F4548, 0xC03F, 0x4C4D, { 0xB9, 0xF2, 0x23, 0x7E, 0xDE, 0x68, 0x63, 0x76 } };
static const GUID G_GPRE = { 0x786E8A1D, 0xB427, 0x4344, { 0x92, 0x07, 0x09, 0xE7, 0x0B, 0xDC, 0xBE, 0xA9 } };
static const GUID G_AWAY = { 0x98A7F580, 0x01F7, 0x48AA, { 0x9C, 0x0F, 0x44, 0x35, 0x2C, 0x29, 0xE5, 0xC0 } };
static const GUID G_SAVE = { 0xE00958C0, 0xC213, 0x4ACE, { 0xAC, 0x77, 0xFE, 0xCC, 0xED, 0x2E, 0xEE, 0xA5 } };
static const GUID G_PERS = { 0x245D8541, 0x3943, 0x4422, { 0xB0, 0x25, 0x13, 0xA7, 0x84, 0xF6, 0x79, 0xB7 } };
static const GUID G_TYPI = { 0x381B4222, 0xF694, 0x41F0, { 0x96, 0x85, 0xFF, 0x5B, 0xB2, 0x60, 0xDF, 0x2E } };
#define SAME208(a, b) (!memcmp(a, &(b), sizeof(GUID)))
static int value208(const GUID *g, PSET208 *s)                                       /* 0: nobody knows this setting's value */
{
    SYSTEM_POWER_STATUS p;
    s->g = *g; s->n = 4; memset(s->v, 0, sizeof s->v);
    if (SAME208(g, G_AC) || SAME208(g, G_BATT)) {
        memset(&p, 0, sizeof p); if (!rex_GetSystemPowerStatus(&p)) return 0;
        if (SAME208(g, G_AC)) s->v[0] = p.ACLineStatus == 0;                         /* PoAc 0, PoDc 1 */
        else s->v[0] = p.BatteryLifePercent <= 100 ? p.BatteryLifePercent : 100;
    } else if (SAME208(g, G_MON) || SAME208(g, G_CONS) || SAME208(g, G_SESS)) s->v[0] = 1;       /* on */
    else if (SAME208(g, G_PRES) || SAME208(g, G_GPRE) || SAME208(g, G_AWAY) || SAME208(g, G_SAVE)) s->v[0] = 0;   /* somebody is there; not away; not saving */
    else if (SAME208(g, G_PERS)) { s->n = 16; memcpy(s->v, &G_TYPI, 16); }            /* "balanced" */
    else return 0;
    return 1;
}
typedef ULONG (CALLBACK *PCB208)(PVOID, ULONG, PVOID);
static void tell208(REG208 *r, const PSET208 *s)
{
    PSET208 *o = &r->out[r->posted++ & 3];                                           /* (read by the window later: it lives as long as the registration) */
    *o = *s; r->last = s->v[0];
    if (r->kind == 0) PostMessageA((HWND)r->to, 0x218 /* WM_POWERBROADCAST */, 0x8013 /* PBT_POWERSETTINGCHANGE */, (LPARAM)o);
    else if (r->kind == 2) ((PCB208)r->cb)(r->ctx, 0x8013, o);
}
static DWORD WINAPI first208(LPVOID p)
{
    PSET208 s; REG208 *r;
    EnterCriticalSection(&g_fcs208);
    for (r = g_r208; r && r != (REG208 *)p; r = r->next) ;                            /* (gone again before its turn) */
    LeaveCriticalSection(&g_fcs208);
    if (r && value208(&r->g, &s)) tell208(r, &s);
    return 0;
}
static DWORD WINAPI watch208(LPVOID p)
{
    REG208 *r; PSET208 s; int any;
    (void)p;
    for (;;) {
        Sleep(10000);
        EnterCriticalSection(&g_fcs208);
        for (any = 0, r = g_r208; r; r = r->next)
            if (SAME208(&r->g, G_AC) || SAME208(&r->g, G_BATT)) { any = 1; if (value208(&r->g, &s) && s.v[0] != r->last) tell208(r, &s); }
        if (!any) { CloseHandle(g_rthr208); g_rthr208 = NULL; }
        LeaveCriticalSection(&g_fcs208);
        if (!any) return 0;
    }
}
static REG208 *reg208(HANDLE to, const GUID *g, DWORD kind)
{
    REG208 *r; DWORD id; SYSTEM_POWER_STATUS p;
    r = (REG208 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *r);
    if (!r) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    r->magic = MAGIC208; if (g) r->g = *g; r->kind = (int)kind; r->to = to;
    if (kind == 2) { r->cb = ((PVOID *)to)[0]; r->ctx = ((PVOID *)to)[1]; }           /* DEVICE_NOTIFY_SUBSCRIBE_PARAMETERS */
    rexl_cs_once(&g_fci208, &g_fcs208);
    EnterCriticalSection(&g_fcs208);
    r->next = g_r208; g_r208 = r;
    if (g && !g_rthr208 && (SAME208(g, G_AC) || SAME208(g, G_BATT)) && rex_GetSystemPowerStatus(&p) && !(p.BatteryFlag & 128) && p.BatteryLifePercent <= 100)
        g_rthr208 = CreateThread(NULL, 0, watch208, NULL, 0, &id);
    LeaveCriticalSection(&g_fcs208);
    if (g && kind != 1) {
        if (kind == 0) first208(r);
        else if (!rex_QueueUserWorkItem(first208, r, 0)) first208(r);                 /* (the callback comes on another thread) */
    }
    return r;
}
static BOOL unreg208(PVOID h)
{
    REG208 **p, *r;
    if (!g_r208) return no208(ERROR_INVALID_HANDLE);
    EnterCriticalSection(&g_fcs208);
    for (p = &g_r208; (r = *p) != NULL && r != (REG208 *)h; p = &r->next) ;
    if (r) { *p = r->next; r->magic = 0; HeapFree(GetProcessHeap(), 0, r); }
    LeaveCriticalSection(&g_fcs208);
    return r ? TRUE : no208(ERROR_INVALID_HANDLE);
}
REXAPI PVOID WINAPI rex_RegisterPowerSettingNotification(HANDLE h, const GUID *g, DWORD fl)
{
    typedef PVOID (WINAPI *P)(HANDLE, const GUID *, DWORD); P f = (P)rexl_proc("USER32.DLL", "RegisterPowerSettingNotification");
    if (f) return f(h, g, fl);
    if (!g || fl > 1) { SetLastError(ERROR_INVALID_PARAMETER); return NULL; }
    if (fl == 0 && !IsWindow((HWND)h)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return NULL; }
    if (fl == 1) { SetLastError(ERROR_NOT_SUPPORTED); return NULL; }                  /* (a service gets no such control before Vista) */
    return reg208(h, g, fl);
}
REXAPI BOOL WINAPI rex_UnregisterPowerSettingNotification(PVOID h)
{ typedef BOOL (WINAPI *P)(PVOID); P f = (P)rexl_proc("USER32.DLL", "UnregisterPowerSettingNotification"); return f ? f(h) : unreg208(h); }
REXAPI DWORD WINAPI rex_PowerSettingRegisterNotification(const GUID *g, DWORD fl, HANDLE to, PVOID *reg)
{
    typedef DWORD (WINAPI *P)(const GUID *, DWORD, HANDLE, PVOID *); P f = (P)rexl_proc("POWRPROF.DLL", "PowerSettingRegisterNotification");
    if (f) return f(g, fl, to, reg);
    if (!g || !to || !reg || fl > 2 || (fl == 0 && !IsWindow((HWND)to)) || (fl == 2 && !((PVOID *)to)[0])) return ERROR_INVALID_PARAMETER;
    if (fl == 1) return ERROR_NOT_SUPPORTED;
    *reg = reg208(to, g, fl);
    return *reg ? ERROR_SUCCESS : ERROR_NOT_ENOUGH_MEMORY;
}
REXAPI DWORD WINAPI rex_PowerSettingUnregisterNotification(PVOID h)
{ typedef DWORD (WINAPI *P)(PVOID); P f = (P)rexl_proc("POWRPROF.DLL", "PowerSettingUnregisterNotification"); return f ? f(h) : unreg208(h) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER; }
/* Going to sleep and waking up: a top-level window hears of it from the system
 * itself (WM_POWERBROADCAST); a callback has a window of ours behind it.
 * Windows NT before 2000 never sleeps. */
static LRESULT CALLBACK sleep208(HWND h, UINT m, WPARAM w, LPARAM l)
{
    REG208 *r;
    if (m == 0x218 && (w == 4 || w == 7 || w == 18)) {                               /* PBT_APMSUSPEND, ...RESUMESUSPEND, ...RESUMEAUTOMATIC */
        EnterCriticalSection(&g_fcs208);
        for (r = g_r208; r; r = r->next) if (r->kind == 3) ((PCB208)r->cb)(r->ctx, (ULONG)w, NULL);
        LeaveCriticalSection(&g_fcs208);
        return TRUE;
    }
    return DefWindowProcA(h, m, w, l);
}
static DWORD WINAPI pump208(LPVOID p)
{
    WNDCLASSA c; MSG m;
    (void)p;
    memset(&c, 0, sizeof c); c.lpfnWndProc = sleep208; c.hInstance = GetModuleHandleA("REXSHIM.DLL"); c.lpszClassName = "RexSleepWatch";
    RegisterClassA(&c);
    if (!CreateWindowA("RexSleepWatch", "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, c.hInstance, NULL)) return 1;
    while (GetMessageA(&m, NULL, 0, 0) > 0) DispatchMessageA(&m);
    return 0;
}
static DWORD sleepreg208(DWORD fl, HANDLE to, PVOID *reg)
{
    static LONG started; DWORD id, v = GetVersion(); HANDLE t; REG208 *r;
    if (!to || !reg || fl > 2 || (fl == 0 && !IsWindow((HWND)to)) || (fl == 2 && !((PVOID *)to)[0])) return ERROR_INVALID_PARAMETER;
    r = reg208(to, NULL, fl); if (!r) return ERROR_NOT_ENOUGH_MEMORY;
    if (fl == 2) {
        r->kind = 3;
        if (((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 5) && rexl_add(&started, 1) == 1 && (t = CreateThread(NULL, 0, pump208, NULL, 0, &id)) != NULL) CloseHandle(t);
    }
    *reg = r;
    return ERROR_SUCCESS;
}
REXAPI DWORD WINAPI rex_PowerRegisterSuspendResumeNotification(DWORD fl, HANDLE to, PVOID *reg)
{ typedef DWORD (WINAPI *P)(DWORD, HANDLE, PVOID *); P f = (P)rexl_proc("POWRPROF.DLL", "PowerRegisterSuspendResumeNotification"); return f ? f(fl, to, reg) : sleepreg208(fl, to, reg); }
REXAPI DWORD WINAPI rex_PowerUnregisterSuspendResumeNotification(PVOID h)
{ typedef DWORD (WINAPI *P)(PVOID); P f = (P)rexl_proc("POWRPROF.DLL", "PowerUnregisterSuspendResumeNotification"); return f ? f(h) : unreg208(h) ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER; }
REXAPI PVOID WINAPI rex_RegisterSuspendResumeNotification(HANDLE to, DWORD fl)
{
    typedef PVOID (WINAPI *P)(HANDLE, DWORD); P f = (P)rexl_proc("USER32.DLL", "RegisterSuspendResumeNotification"); PVOID h = NULL; DWORD e;
    if (f) return f(to, fl);
    e = sleepreg208(fl, to, &h); if (e) SetLastError(e);
    return e ? NULL : h;
}
REXAPI BOOL WINAPI rex_UnregisterSuspendResumeNotification(PVOID h)
{ typedef BOOL (WINAPI *P)(PVOID); P f = (P)rexl_proc("USER32.DLL", "UnregisterSuspendResumeNotification"); return f ? f(h) : unreg208(h); }

/* ======================================================================== */
/*  Desktop Window Manager: composition is off                              */
/* ======================================================================== */
#define DWM_OFF208 ((LONG)0x80263001UL)                                              /* DWM_E_COMPOSITIONDISABLED */
#define DWM208(name, args, call, r) REXAPI LONG WINAPI rex_##name args { typedef LONG (WINAPI *P) args; P f = (P)rexl_proc("DWMAPI.DLL", #name); if (f) return f call; return r; }
/* a program that takes composition for granted (shimapi429.c) */
int rexsh_extend29(HWND h, const int *m); int rexsh_setattr29(HWND h, DWORD a, const void *p, DWORD n); int rexsh_getattr29(HWND h, DWORD a, void *p, DWORD n);
static int asked208; int rexsh_glassoff(void) { return asked208; }
DWM208(DwmSetWindowAttribute, (HWND h, DWORD a, LPCVOID p, DWORD n), (h, a, p, n), (rexsh_setattr29(h, a, p, n) ? 0 : DWM_OFF208))
DWM208(DwmGetWindowAttribute, (HWND h, DWORD a, PVOID p, DWORD n), (h, a, p, n), (rexsh_getattr29(h, a, p, n) ? 0 : DWM_OFF208))
DWM208(DwmExtendFrameIntoClientArea, (HWND h, const void *m), (h, m), (rexsh_extend29(h, (const int *)m) ? 0 : DWM_OFF208))
DWM208(DwmEnableBlurBehindWindow, (HWND h, const void *b), (h, b), DWM_OFF208)
DWM208(DwmFlush, (void), (), DWM_OFF208)
DWM208(DwmEnableMMCSS, (BOOL e), (e), DWM_OFF208)
DWM208(DwmGetCompositionTimingInfo, (HWND h, PVOID t), (h, t), DWM_OFF208)
DWM208(DwmInvalidateIconicBitmaps, (HWND h), (h), DWM_OFF208)
DWM208(DwmSetIconicThumbnail, (HWND h, HBITMAP b, DWORD fl), (h, b, fl), DWM_OFF208)
DWM208(DwmSetIconicLivePreviewBitmap, (HWND h, HBITMAP b, POINT *p, DWORD fl), (h, b, p, fl), DWM_OFF208)
DWM208(DwmEnableComposition, (UINT on), (on), on ? DWM_OFF208 : 0)                   /* (off is what it is) */
DWM208(DwmRegisterThumbnail, (HWND d, HWND s, PVOID *t), (d, s, t), (t ? (void)(*t = NULL) : (void)0, DWM_OFF208))
DWM208(DwmUnregisterThumbnail, (PVOID t), (t), E_ARG208)
DWM208(DwmUpdateThumbnailProperties, (PVOID t, const void *p), (t, p), E_ARG208)
DWM208(DwmQueryThumbnailSourceSize, (PVOID t, SIZE *s), (t, s), E_ARG208)
DWM208(DwmGetTransportAttributes, (BOOL *r, BOOL *c, DWORD *g), (r, c, g), DWM_OFF208)
DWM208(DwmModifyPreviousDxFrameDuration, (HWND h, int n, BOOL rel), (h, n, rel), DWM_OFF208)
DWM208(DwmSetDxFrameDuration, (HWND h, int n), (h, n), DWM_OFF208)
DWM208(DwmSetPresentParameters, (HWND h, PVOID p), (h, p), DWM_OFF208)
REXAPI LONG WINAPI rex_DwmIsCompositionEnabled(BOOL *on)
{
    typedef LONG (WINAPI *P)(BOOL *); P f = (P)rexl_proc("DWMAPI.DLL", "DwmIsCompositionEnabled");
    if (f) return f(on);
    if (!on) return E_ARG208;
    *on = FALSE; asked208 = 1;
    return 0;
}
REXAPI LONG WINAPI rex_DwmGetColorizationColor(DWORD *c, BOOL *o)
{
    typedef LONG (WINAPI *P)(DWORD *, BOOL *); P f = (P)rexl_proc("DWMAPI.DLL", "DwmGetColorizationColor");
    if (f) return f(c, o);
    if (!c || !o) return E_ARG208;
    return DWM_OFF208;
}

/* ======================================================================== */
/*  Themes: the system's values without one                                 */
/* ======================================================================== */
#define T_HANDLE208 ((LONG)0x80070006UL)
#define T_PARAM208  ((LONG)0x80030057UL)                                             /* STG_E_INVALIDPARAMETER, which uxtheme uses */
int rexsh_istheme29(HANDLE t); int rexsh_font29(int id, LOGFONTW *lf);                 /* shimapi429.c */
REXAPI LONG WINAPI rex_GetThemeSysFont(HANDLE t, int id, LOGFONTW *lf)
{
    typedef LONG (WINAPI *P)(HANDLE, int, LOGFONTW *); P f = (P)rexl_proc("UXTHEME.DLL", "GetThemeSysFont"); NONCLIENTMETRICSW m;
    if (rexsh_istheme29(t)) return rexsh_font29(id, lf) ? 0 : T_PARAM208;
    if (f) return f(t, id, lf);
    if (t) return T_HANDLE208;
    if (id < 801 || id > 806 || !lf) return T_PARAM208;
    if (id == 806) return rex_SystemParametersInfoW(SPI_GETICONTITLELOGFONT, sizeof *lf, lf, 0) ? 0 : (LONG)(0x80070000UL | (GetLastError() & 0xFFFF));
    memset(&m, 0, sizeof m); m.cbSize = sizeof m;
    if (!rex_SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof m, &m, 0)) return (LONG)(0x80070000UL | (GetLastError() & 0xFFFF));
    *lf = id == 801 ? m.lfCaptionFont : id == 802 ? m.lfSmCaptionFont : id == 803 ? m.lfMenuFont : id == 804 ? m.lfStatusFont : m.lfMessageFont;
    return 0;
}
REXAPI BOOL WINAPI rex_GetThemeSysBool(HANDLE t, int id)
{   /* TMT_FLATMENUS is the only one: menus are raised before XP */
    typedef BOOL (WINAPI *P)(HANDLE, int); P f = (P)rexl_proc("UXTHEME.DLL", "GetThemeSysBool");
    if (f) return f(t, id);
    SetLastError(t ? ERROR_INVALID_HANDLE : id == 1001 ? 0 : (DWORD)T_PARAM208);
    return FALSE;
}
REXAPI LONG WINAPI rex_GetThemeSysInt(HANDLE t, int id, int *v)
{
    typedef LONG (WINAPI *P)(HANDLE, int, int *); P f = (P)rexl_proc("UXTHEME.DLL", "GetThemeSysInt");
    if (f) return f(t, id, v);
    (void)id; (void)v;
    return T_HANDLE208;                                                              /* (it exists in a theme only) */
}

/* ======================================================================== */
/*  shell32                                                                 */
/* ======================================================================== */
static WCHAR g_aumi208[130];
REXAPI LONG WINAPI rex_SetCurrentProcessExplicitAppUserModelID(PCWSTR id)
{
    typedef LONG (WINAPI *P)(PCWSTR); P f = (P)rexl_proc("SHELL32.DLL", "SetCurrentProcessExplicitAppUserModelID"); int i;
    if (f) return f(id);
    if (!id || !id[0]) return E_ARG208;
    for (i = 0; id[i]; i++) if (i >= 128 || id[i] == ' ') return E_ARG208;
    lstrcpyW(g_aumi208, id);
    return 0;
}
REXAPI LONG WINAPI rex_GetCurrentProcessExplicitAppUserModelID(PWSTR *id)
{
    typedef LONG (WINAPI *P)(PWSTR *); P f = (P)rexl_proc("SHELL32.DLL", "GetCurrentProcessExplicitAppUserModelID");
    if (f) return f(id);
    if (!id) return E_ARG208;
    *id = NULL;
    if (!g_aumi208[0]) return (LONG)0x80004005UL;                                    /* E_FAIL: none was set */
    *id = (PWSTR)rex_CoTaskMemAlloc(((size_t)lstrlenW(g_aumi208) + 1) * sizeof(WCHAR));
    if (!*id) return (LONG)0x8007000EUL;
    lstrcpyW(*id, g_aumi208);
    return 0;
}
REXAPI LONG WINAPI rex_SHQueryUserNotificationState(int *st)
{
    typedef LONG (WINAPI *P)(int *); P f = (P)rexl_proc("SHELL32.DLL", "SHQueryUserNotificationState"); HWND w; RECT r; char c[64]; LONG s;
    if (f) return f(st);
    if (!st) return E_ARG208;
    *st = 5;                                                                         /* QUNS_ACCEPTS_NOTIFICATIONS */
    w = GetForegroundWindow();
    if (w && w != GetDesktopWindow() && GetWindowRect(w, &r) && r.left <= 0 && r.top <= 0 && r.right >= GetSystemMetrics(SM_CXSCREEN) && r.bottom >= GetSystemMetrics(SM_CYSCREEN)) {
        s = GetWindowLongA(w, GWL_STYLE);
        if (!GetClassNameA(w, c, sizeof c)) c[0] = 0;
        if (!(s & WS_CAPTION) == !(s & (WS_DLGFRAME | WS_BORDER)) && (s & WS_CAPTION) != WS_CAPTION && lstrcmpiA(c, "Progman") && lstrcmpiA(c, "WorkerW"))
            *st = 2;                                                                 /* QUNS_BUSY: a program over the whole screen */
    }
    return 0;
}
