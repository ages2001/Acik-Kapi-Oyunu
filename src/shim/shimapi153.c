/*
 * shimapi153.c - RetroExtender shim, batch 153: calls queued to a thread
 *                (user APCs) on Windows NT 3.1 and 3.5
 * by ages2001
 *
 *   QueueUserAPC came with Windows NT 3.51 / 95 (shimapi12.c), and the native
 *   function under it, NtQueueApcThread, with it.  The waits that let such
 *   calls through are older: SleepEx, WaitForSingleObjectEx and
 *   WaitForMultipleObjectsEx are there on NT 3.1, for ReadFileEx and
 *   WriteFileEx.  MsgWaitForMultipleObjectsEx and SignalObjectAndWait are
 *   REXSHIM's there.
 *
 *   Here each thread has its queue.  Who queues a call puts it there and wakes
 *   the thread: NtAlertThread ends a wait that lets calls through and that the
 *   native functions make (KERNEL32's own would wait on, so they are called
 *   directly), and an event object ends one for messages.  The thread makes
 *   the calls itself, in their order, and its wait answers WAIT_IO_COMPLETION.
 *   Calls the system queues (ReadFileEx) come through as before.
 *
 *   Measured on NT 3.1: Winamp loads its cover pictures in other threads and
 *   gets them this way; none came, and it waited for them for ever when it
 *   ended.  APCTEST gives the same answers as Wine.  Not done: a call queued to
 *   a thread that has not begun to run is made in its first such wait, not
 *   before its first instruction.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

typedef LONG (WINAPI *P_ALERT)(HANDLE);
typedef LONG (WINAPI *P_WAITN)(ULONG, const HANDLE *, ULONG, BOOLEAN, const LARGE_INTEGER *);
typedef LONG (WINAPI *P_QIT)(HANDLE, ULONG, PVOID, ULONG, PULONG);
typedef ULONG (WINAPI *P_ERR)(LONG);
static P_ALERT f_alert; static P_WAITN f_wait; static P_QIT f_qit; static P_ERR f_err;

typedef struct APC153 { struct APC153 *next; PAPCFUNC fn; ULONG_PTR data; } APC153;
typedef struct Q153 { struct Q153 *next; DWORD tid; HANDLE ev; APC153 *first, *last; } Q153;
static Q153 *g_q153; static CRITICAL_SECTION g_cs153; static LONG volatile g_ci153;

/* a system without such calls that has what is needed for them */
static int emu153(void)
{
    static int r = -1; HMODULE n, k; char v[4];
    if (r >= 0) return r;
    n = GetModuleHandleA("NTDLL.DLL"); k = GetModuleHandleA("KERNEL32.DLL");
    if (!n || (GetVersion() & 0x80000000UL)) return r = 0;
    if ((GetProcAddress(k, "QueueUserAPC") || GetProcAddress(n, "NtQueueApcThread")) && !(GetEnvironmentVariableA("REX_TEST_NOAPC", v, sizeof v) > 0 && v[0] == '1')) return r = 0;
    f_alert = (P_ALERT)GetProcAddress(n, "NtAlertThread"); f_wait = (P_WAITN)GetProcAddress(n, "NtWaitForMultipleObjects");
    f_qit = (P_QIT)GetProcAddress(n, "NtQueryInformationThread"); f_err = (P_ERR)GetProcAddress(n, "RtlNtStatusToDosError");
    return r = f_alert && f_wait && f_qit && f_err;
}
/* can calls be queued to a thread here, by the system or this way? */
int rexsh_has_apc(void)
{
    return GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "QueueUserAPC") != NULL || (GetModuleHandleA("NTDLL.DLL") && GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueueApcThread") != NULL) || emu153();
}
/* (caller holds the lock) */
static Q153 *queue153(DWORD tid, int make)
{
    Q153 *q;
    for (q = g_q153; q && q->tid != tid; q = q->next) ;
    if (!q && make && (q = (Q153 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *q)) != NULL) {
        q->ev = CreateEventA(NULL, FALSE, FALSE, NULL);
        if (!q->ev) { HeapFree(GetProcessHeap(), 0, q); return NULL; }
        q->tid = tid; q->next = g_q153; g_q153 = q;
    }
    return q;
}
static void lock153(void) { rexl_cs_once(&g_ci153, &g_cs153); EnterCriticalSection(&g_cs153); }
/* a thread ends: its number may be another one's soon (shimmain.c) */
void rexsh_apc_thread(void)
{
    Q153 **p, *q; APC153 *a; DWORD tid = GetCurrentThreadId();
    if (!g_q153) return;
    lock153();
    for (p = &g_q153; (q = *p) != NULL && q->tid != tid; p = &q->next) ;
    if (q) *p = q->next;
    LeaveCriticalSection(&g_cs153);
    if (q) { while ((a = q->first) != NULL) { q->first = a->next; HeapFree(GetProcessHeap(), 0, a); } CloseHandle(q->ev); HeapFree(GetProcessHeap(), 0, q); }
}
/* QueueUserAPC where the system has none (shimapi12.c); -1: not here either */
int rexsh_apc_queue(PAPCFUNC fn, HANDLE th, ULONG_PTR data)
{
    struct { LONG exit; PVOID teb; ULONG_PTR pid, tid; ULONG_PTR mask; LONG prio, base; } b; APC153 *a; Q153 *q = NULL;
    if (!emu153()) return -1;
    memset(&b, 0, sizeof b);
    if (f_qit(th, 0, &b, sizeof b, NULL) < 0) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    if (b.exit != 0x103 /* STATUS_PENDING */) { SetLastError(ERROR_GEN_FAILURE); return 0; }              /* it has ended */
    if (b.pid != GetCurrentProcessId()) { SetLastError(ERROR_NOT_SUPPORTED); return 0; }               /* (another program's memory) */
    a = (APC153 *)HeapAlloc(GetProcessHeap(), 0, sizeof *a);
    if (!a) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    a->next = NULL; a->fn = fn; a->data = data;
    lock153();
    q = queue153((DWORD)b.tid, 1);
    if (q) { if (q->last) q->last->next = a; else q->first = a; q->last = a; SetEvent(q->ev); }
    LeaveCriticalSection(&g_cs153);
    if (!q) { HeapFree(GetProcessHeap(), 0, a); SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    f_alert(th);
    return 1;
}
/* the calls queued to this thread, how many there were */
static int run153(void)
{
    Q153 *q; APC153 *a; int n = 0;
    if (!g_q153) return 0;
    for (;;) {
        lock153();
        q = queue153(GetCurrentThreadId(), 0); a = q ? q->first : NULL;
        if (a) { q->first = a->next; if (!q->first) q->last = NULL; }
        LeaveCriticalSection(&g_cs153);
        if (!a) return n;
        a->fn(a->data); n++;
        HeapFree(GetProcessHeap(), 0, a);
    }
}
static LARGE_INTEGER *due153(LARGE_INTEGER *t, DWORD ms, DWORD t0)    /* what is left of ms, as NT takes it */
{
    DWORD gone = GetTickCount() - t0;
    if (ms == INFINITE) return NULL;
    t->QuadPart = -(LONGLONG)(gone >= ms ? 0 : ms - gone) * 10000;
    return t;
}
/* handles only KERNEL32 knows: standard ones by number, console ones */
static int own153(DWORD n, const HANDLE *h)
{
    DWORD i;
    for (i = 0; i < n; i++) { LONG_PTR v = (LONG_PTR)h[i]; if (v == -10 || v == -11 || v == -12 || (v > 0 && (v & 3) == 3)) return 1; }
    return 0;
}
/* a wait that lets calls through */
static DWORD wait153(DWORD n, const HANDLE *h, BOOL all, DWORD ms)
{
    DWORD t0 = GetTickCount(), r; LARGE_INTEGER t; LONG s;
    if (own153(n, h)) for (;;) {                               /* in slices: nobody can end this one */
        DWORD gone = GetTickCount() - t0, left = ms == INFINITE ? INFINITE : gone >= ms ? 0 : ms - gone;
        if (run153()) return WAIT_IO_COMPLETION;
        r = WaitForMultipleObjectsEx(n, h, all, left < 50 ? left : 50, TRUE);
        if (r != WAIT_TIMEOUT || left <= 50) return r;
    }
    for (;;) {
        if (run153()) return WAIT_IO_COMPLETION;
        s = f_wait(n, h, all ? 0 /* WaitAll */ : 1, TRUE, due153(&t, ms, t0));
        if (s == 0x101 /* STATUS_ALERTED */) continue;
        if (s == 0xC0 /* STATUS_USER_APC */) return WAIT_IO_COMPLETION;
        if (s < 0) { SetLastError(f_err(s)); return WAIT_FAILED; }
        r = (DWORD)s;
        if (all && r < n) r = WAIT_OBJECT_0;                    /* (as shimapi202.c) */
        if (all && r >= WAIT_ABANDONED_0 && r < WAIT_ABANDONED_0 + n) r = WAIT_ABANDONED_0;
        return r;
    }
}
/* for WaitForMultipleObjectsEx (shimapi202.c); 0: the system's own will do */
int rexsh_apc_wait(DWORD n, const HANDLE *h, BOOL all, DWORD ms, DWORD *r)
{
    if (!emu153() || !n || !h || n > MAXIMUM_WAIT_OBJECTS || IsBadReadPtr(h, n * sizeof(HANDLE))) return 0;
    *r = wait153(n, h, all, ms);
    return 1;
}
REXAPI DWORD WINAPI rex_WaitForSingleObjectEx(HANDLE h, DWORD ms, BOOL alert)
{
    if (!alert || !emu153()) return WaitForSingleObjectEx(h, ms, alert);
    return wait153(1, &h, FALSE, ms);
}
REXAPI DWORD WINAPI rex_SleepEx(DWORD ms, BOOL alert)
{
    DWORD t0; LARGE_INTEGER t; LONG s; HANDLE ev; Q153 *q;
    if (!alert || !emu153()) return SleepEx(ms, alert);
    lock153(); q = queue153(GetCurrentThreadId(), 1); ev = q ? q->ev : NULL; LeaveCriticalSection(&g_cs153);
    if (!ev) return SleepEx(ms, alert);
    for (t0 = GetTickCount(); ; ) {
        if (run153()) return WAIT_IO_COMPLETION;
        s = f_wait(1, &ev, 1, TRUE, due153(&t, ms, t0));
        if (s == 0x101 || s == 0) continue;
        return s == 0xC0 ? WAIT_IO_COMPLETION : 0;
    }
}
/* MsgWaitForMultipleObjectsEx where the system has none (shimapi12.c) */
DWORD rexsh_msgwait(DWORD n, const HANDLE *h, DWORD ms, DWORD wake, DWORD fl)
{
    HANDLE hh[MAXIMUM_WAIT_OBJECTS]; DWORD t0 = GetTickCount(), r, gone; Q153 *q; int alert = (fl & 2 /* MWMO_ALERTABLE */) && emu153();
    if (alert && run153()) return WAIT_IO_COMPLETION;
    /* what lies in the queue already, looked at or not */
    if ((fl & 4 /* MWMO_INPUTAVAILABLE */) && !(fl & 1) && HIWORD(GetQueueStatus(wake & 0xFF))) return WAIT_OBJECT_0 + n;
    if (alert && !(fl & 1 /* MWMO_WAITALL */) && n + 2 < MAXIMUM_WAIT_OBJECTS && (!n || (h && !IsBadReadPtr(h, n * sizeof(HANDLE))))) {
        lock153(); q = queue153(GetCurrentThreadId(), 1); hh[n] = q ? q->ev : NULL; LeaveCriticalSection(&g_cs153);
        if (n) memcpy(hh, h, n * sizeof(HANDLE));
        while (hh[n]) {
            gone = GetTickCount() - t0;
            r = MsgWaitForMultipleObjects(n + 1, hh, FALSE, ms == INFINITE ? INFINITE : gone >= ms ? 0 : ms - gone, wake);
            if (r == WAIT_OBJECT_0 + n) { if (run153()) return WAIT_IO_COMPLETION; continue; }
            return r == WAIT_OBJECT_0 + n + 1 ? WAIT_OBJECT_0 + n : r;
        }
    }
    return MsgWaitForMultipleObjects(n, (HANDLE *)h, (fl & 1) != 0, ms, wake);
}
