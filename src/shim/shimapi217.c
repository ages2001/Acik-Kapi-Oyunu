/*
 * shimapi217.c - RetroExtender shim, batch 217: asynchronous procedure calls before Windows NT 4.0
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * QueueUserAPC came with Windows NT 4.0 and 95.  NT 3.1, 3.5 and 3.51 have the
 * kernel's side of it - ReadFileEx calls a function in the thread that began
 * the transfer, inside its next alertable wait - but no call that queues a
 * function for a thread.  So a thread here gets a pipe of its own with a read
 * begun on it before its first alertable wait.  QueueUserAPC puts the function
 * into the thread's list and writes one byte: the read ends, the system
 * interrupts the thread's alertable wait as it does for a real one
 * (WAIT_IO_COMPLETION), and the routine works the list off.
 *
 * A thread of another process cannot be reached; that fails with
 * ERROR_NOT_SUPPORTED.
 *
 *   kernel32  QueueUserAPC QueueUserAPC2 SleepEx WaitForSingleObjectEx
 *             WaitForMultipleObjectsEx SignalObjectAndWait GetOverlappedResult
 *   user32    MsgWaitForMultipleObjectsEx: MWMO_ALERTABLE, MWMO_INPUTAVAILABLE
 *             (its other flags were passed over before).  NT 4.0 has the
 *             function without MWMO_INPUTAVAILABLE (Windows 98 / 2000): it
 *             answers error 87 at once (USER32: test ecx, 0FFFFFFFCh), and
 *             Winamp's setup ran in a circle.  There the queue is asked first
 *             and the flag left out.
 *   ntdll     NtDelayExecution NtWaitForSingleObject NtWaitForMultipleObjects
 *             NtTestAlert
 */
#include <windows.h>
#include <stddef.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define K217(P, n) P f = (P)rexl_proc("KERNEL32.DLL", n)
#define PEND217 0x103UL                                   /* STATUS_PENDING */
static BOOL no217(DWORD e) { SetLastError(e); return FALSE; }

typedef struct R217 { struct R217 *next; void *fn; int kind; ULONG_PTR a; DWORD lo, hi; void *tag; } R217;      /* (kind 2: NtQueueApcThread's three numbers in a, lo, hi) */
typedef struct T217 { struct T217 *next; DWORD tid; HANDLE rd, wr; OVERLAPPED ov; BYTE b; LONG kicked; BOOL up; R217 *first, *last; HANDLE msg; } T217;
static T217 *g_t217, *g_free217; static CRITICAL_SECTION g_cs217; static LONG g_i217; static int g_need = -1;
static void lock217(void) { rexl_cs_once(&g_i217, &g_cs217); EnterCriticalSection(&g_cs217); }
#define unlock217() LeaveCriticalSection(&g_cs217)

/* does this system need it: Windows NT without NtQueueApcThread */
int rexsh_apc_own(void)
{
    if (g_need < 0) g_need = !(GetVersion() & 0x80000000UL) && !rexl_proc("NTDLL.DLL", "NtQueueApcThread") && !rexl_proc("KERNEL32.DLL", "QueueUserAPC");
    return g_need;
}
static T217 *rec217(DWORD tid, BOOL make)                 /* (inside the lock) */
{
    T217 *t;
    for (t = g_t217; t; t = t->next) if (t->tid == tid) return t;
    if (!make) return NULL;
    if ((t = g_free217) != NULL) g_free217 = t->next; else t = (T217 *)HeapAlloc(GetProcessHeap(), 0, sizeof *t);
    if (!t) return NULL;
    memset(t, 0, sizeof *t); t->tid = tid; t->next = g_t217; g_t217 = t;
    return t;
}
static void kick217(T217 *t) { DWORD n; BYTE c = 1; if (t->up && !InterlockedExchange(&t->kicked, 1)) WriteFile(t->wr, &c, 1, &n, NULL); }
/* the routine of the read: runs in the thread itself, inside an alertable wait */
static void CALLBACK done217(DWORD err, DWORD n, LPOVERLAPPED ov)
{
    T217 *t = (T217 *)((BYTE *)ov - offsetof(T217, ov)); R217 *r;
    (void)n;
    if (err) return;                                      /* the pipe was closed */
    InterlockedExchange(&t->kicked, 0);
    ReadFileEx(t->rd, &t->b, 1, &t->ov, done217);          /* first: a function may wait again */
    for (;;) {
        R217 c;
        lock217(); r = t->first; if (r) { t->first = r->next; if (!t->first) t->last = NULL; } unlock217();
        if (!r) break;
        c = *r; HeapFree(GetProcessHeap(), 0, r);          /* (it may leave this thread by a jump) */
        if (c.kind == 1) ((void (CALLBACK *)(void *, DWORD, DWORD))c.fn)((void *)c.a, c.lo, c.hi); 
        else if (c.kind == 2) ((void (NTAPI *)(ULONG_PTR, ULONG_PTR, ULONG_PTR))c.fn)(c.a, c.lo, c.hi);
        else ((PAPCFUNC)c.fn)(c.a);
    }
}
/* before an alertable wait of the calling thread */
void rexsh_apc_ready(void)
{
    T217 *t; char nm[64]; DWORD e;
    if (!rexsh_apc_own()) return;
    e = GetLastError();
    lock217(); t = rec217(GetCurrentThreadId(), TRUE); unlock217();
    if (t && !t->up) {
        wsprintfA(nm, "\\\\.\\pipe\\RexApc.%lx.%lx", GetCurrentProcessId(), t->tid);
        t->rd = CreateNamedPipeA(nm, PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE, 1, 64, 64, 0, NULL);
        if (t->rd != INVALID_HANDLE_VALUE) {
            t->wr = CreateFileA(nm, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
            if (t->wr == INVALID_HANDLE_VALUE || !ReadFileEx(t->rd, &t->b, 1, &t->ov, done217)) { if (t->wr != INVALID_HANDLE_VALUE) CloseHandle(t->wr); CloseHandle(t->rd); }
            else t->up = TRUE;
        }
    }
    if (t && t->up && t->first) kick217(t);
    SetLastError(e);
}
/* DLL_THREAD_DETACH */
void rexsh_apc_thread(void)
{
    T217 *t, **q; R217 *r, *x; DWORD me;
    if (g_i217 == 0) return;                               /* never used */
    me = GetCurrentThreadId();
    lock217();
    for (q = &g_t217; (t = *q) != NULL && t->tid != me; q = &t->next) ;
    if (t) *q = t->next;
    unlock217();
    if (!t) return;
    if (t->up) { CloseHandle(t->wr); CloseHandle(t->rd); t->up = FALSE; }
    if (t->msg) { CloseHandle(t->msg); t->msg = NULL; }
    for (r = t->first; r; r = x) { x = r->next; HeapFree(GetProcessHeap(), 0, r); }
    t->first = t->last = NULL;
    lock217(); t->next = g_free217; g_free217 = t; unlock217();      /* (kept: the read may still write to it) */
}
/* kind 0: fn(a), 1: a timer's fn(a, low, high); tag: whose it is */
int rexsh_apc_put(DWORD tid, void *fn, int kind, ULONG_PTR a, DWORD lo, DWORD hi, void *tag)
{
    R217 *r = (R217 *)HeapAlloc(GetProcessHeap(), 0, sizeof *r); T217 *t; int ok = 0;
    if (!r) return 0;
    r->next = NULL; r->fn = fn; r->kind = kind; r->a = a; r->lo = lo; r->hi = hi; r->tag = tag;
    lock217();
    t = rec217(tid, TRUE);
    if (t) { if (t->last) t->last->next = r; else t->first = r; t->last = r; kick217(t); if (t->msg) SetEvent(t->msg); ok = 1; }
    unlock217();
    if (!ok) HeapFree(GetProcessHeap(), 0, r);
    return ok;
}
int rexsh_apc_put3(DWORD tid, void *fn, ULONG_PTR a, ULONG_PTR b, ULONG_PTR c) { return rexsh_apc_put(tid, fn, 2, a, (DWORD)b, (DWORD)c, NULL); }      /* (32-bit systems only) */
/* a timer that is set again or cancelled: its call that waits is taken back */
void rexsh_apc_drop(void *tag)
{
    T217 *t; R217 *r, **q;
    if (!tag || !g_i217) return;
    lock217();
    for (t = g_t217; t; t = t->next) { t->last = NULL; for (q = &t->first; (r = *q) != NULL; ) if (r->tag == tag) { *q = r->next; HeapFree(GetProcessHeap(), 0, r); } else { t->last = r; q = &r->next; } }
    unlock217();
}
REXAPI DWORD WINAPI rex_QueueUserAPC(PAPCFUNC fn, HANDLE th, ULONG_PTR data)
{
    typedef DWORD (WINAPI *P)(PAPCFUNC, HANDLE, ULONG_PTR); K217(P, "QueueUserAPC"); typedef LONG (WINAPI *PN)(HANDLE, PVOID, PVOID, PVOID, PVOID); PN n;
    typedef LONG (WINAPI *Q)(HANDLE, int, PVOID, ULONG, PULONG); Q q; struct { LONG st; PVOID teb; ULONG_PTR pid, tid, aff; LONG pri, bpri; } b; DWORD c;
    if (f) return f(fn, th, data);
    n = (PN)rexl_proc("NTDLL.DLL", "NtQueueApcThread");
    if (n) { if (n(th, (PVOID)fn, (PVOID)data, NULL, NULL) >= 0) return 1; SetLastError(ERROR_INVALID_HANDLE); return 0; }
    q = (Q)rexl_proc("NTDLL.DLL", "NtQueryInformationThread");
    if (!rexsh_apc_own() || !q) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    if (q(th, 0, &b, sizeof b, NULL) < 0) { SetLastError(ERROR_INVALID_HANDLE); return 0; }
    if (b.pid != GetCurrentProcessId()) { SetLastError(ERROR_NOT_SUPPORTED); return 0; }
    if (GetExitCodeThread(th, &c) && c != STILL_ACTIVE) { SetLastError(ERROR_GEN_FAILURE); return 0; }
    if (!rexsh_apc_put((DWORD)b.tid, (void *)fn, 0, data, 0, 0, NULL)) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; }
    return 1;
}
/* (Windows 10: flags for calls that do not wait for an alertable wait - those need the kernel) */
REXAPI BOOL WINAPI rex_QueueUserAPC2(PAPCFUNC fn, HANDLE th, ULONG_PTR data, int fl)
{ typedef BOOL (WINAPI *P)(PAPCFUNC, HANDLE, ULONG_PTR, int); K217(P, "QueueUserAPC2"); if (f) return f(fn, th, data, fl); if (fl) return no217(ERROR_NOT_SUPPORTED); return rex_QueueUserAPC(fn, th, data) != 0; }

/* ---- the alertable waits ------------------------------------------------------------- */
REXAPI DWORD WINAPI rex_SleepEx(DWORD ms, BOOL al) { if (al) rexsh_apc_ready(); return (SleepEx)(ms, al); }
REXAPI DWORD WINAPI rex_WaitForSingleObjectEx(HANDLE h, DWORD ms, BOOL al) { if (al) rexsh_apc_ready(); return (WaitForSingleObjectEx)(h, ms, al); }
static DWORD all217(DWORD r, DWORD n) { if (r > WAIT_OBJECT_0 && r < WAIT_OBJECT_0 + n) return WAIT_OBJECT_0; if (r > WAIT_ABANDONED_0 && r < WAIT_ABANDONED_0 + n) return WAIT_ABANDONED_0; return r; }
int rexsh_pseudo(DWORD n, const HANDLE *h);                                          /* shimapi202.c */
REXAPI DWORD WINAPI rex_WaitForMultipleObjectsEx(DWORD n, const HANDLE *h, BOOL all, DWORD ms, BOOL al)
{ DWORD r; if (rexsh_pseudo(n, h)) { SetLastError(ERROR_INVALID_HANDLE); return WAIT_FAILED; } if (al) rexsh_apc_ready(); r = (WaitForMultipleObjectsEx)(n, h, all, ms, al); return all ? all217(r, n) : r; }      /* (all of them: shimapi202.c) */
/* signal one object, wait for another: two steps here, before Windows NT 4.0 */
REXAPI DWORD WINAPI rex_SignalObjectAndWait(HANDLE sig, HANDLE w, DWORD ms, BOOL al)
{
    typedef DWORD (WINAPI *P)(HANDLE, HANDLE, DWORD, BOOL); K217(P, "SignalObjectAndWait");
    if (f) return f(sig, w, ms, al);
    if (!SetEvent(sig)) { DWORD e = GetLastError(); if (e == ERROR_INVALID_HANDLE && !ReleaseMutex(sig) && !ReleaseSemaphore(sig, 1, NULL)) { if (GetLastError() == ERROR_TOO_MANY_POSTS || GetLastError() == ERROR_NOT_OWNER) return WAIT_FAILED; SetLastError(ERROR_INVALID_HANDLE); return WAIT_FAILED; } else if (e != ERROR_INVALID_HANDLE) return WAIT_FAILED; }
    return rex_WaitForSingleObjectEx(w, ms, al);
}
typedef LONG (WINAPI *NW217)(HANDLE, BOOLEAN, PLARGE_INTEGER); typedef LONG (WINAPI *NM217)(ULONG, const HANDLE *, int, BOOLEAN, PLARGE_INTEGER); typedef LONG (WINAPI *NT217)(void);
/* (NTDLL of Windows 9x has none of these: the Win32 wait with the native answers.  Go's runtime looks NtWaitForSingleObject up) */
LONG WINAPI rex_NtQuerySystemTime(PLARGE_INTEGER t);                                 /* shimapi206.c; NtDelayExecution is there too */
static DWORD ms217(const LARGE_INTEGER *t)
{
    LONGLONG d;
    if (!t) return INFINITE;
    d = t->QuadPart;
    if (d > 0) { LARGE_INTEGER n; rex_NtQuerySystemTime(&n); d = n.QuadPart - d; if (d > 0) d = 0; }
    d = (-d + 9999) / 10000;
    return d >= 0x7FFFFFFF ? 0x7FFFFFFFUL : (DWORD)d;
}
static LONG st217(DWORD r)
{
    if (r != WAIT_FAILED) return (LONG)r;                                            /* STATUS_WAIT_0, _ABANDONED_WAIT_0, STATUS_USER_APC, STATUS_TIMEOUT: the same numbers */
    switch (GetLastError()) { case ERROR_INVALID_HANDLE: return (LONG)0xC0000008L; case ERROR_ACCESS_DENIED: return (LONG)0xC0000022L; }
    return (LONG)0xC000000DL;
}
REXAPI LONG WINAPI rex_NtWaitForSingleObject(HANDLE h, BOOLEAN al, PLARGE_INTEGER t)
{
    static NW217 f; if (!f) f = (NW217)rexl_proc("NTDLL.DLL", "NtWaitForSingleObject");
    if (al) rexsh_apc_ready();
    return f ? f(h, al, t) : st217((WaitForSingleObjectEx)(h, ms217(t), al));
}
REXAPI LONG WINAPI rex_NtWaitForMultipleObjects(ULONG n, const HANDLE *h, int any, BOOLEAN al, PLARGE_INTEGER t)
{
    static NM217 f; if (!f) f = (NM217)rexl_proc("NTDLL.DLL", "NtWaitForMultipleObjects");
    if (rexsh_pseudo(n, h)) return (LONG)0xC0000008L;                                 /* STATUS_INVALID_HANDLE */
    if (al) rexsh_apc_ready();
    return f ? f(n, h, any, al, t) : !n || n > MAXIMUM_WAIT_OBJECTS ? (LONG)0xC00000EFL : st217((WaitForMultipleObjectsEx)(n, h, !any, ms217(t), al));      /* STATUS_INVALID_PARAMETER_1 */
}
REXAPI LONG WINAPI rex_NtTestAlert(void)
{
    static NT217 f; if (!f) f = (NT217)rexl_proc("NTDLL.DLL", "NtTestAlert");
    rexsh_apc_ready();
    if (f) return f();
    (SleepEx)(0, TRUE);
    return 0;
}

/* ---- messages, objects and calls -------------------------------------------------------
 * MsgWaitForMultipleObjects of NT 3.x and 95 knows only "all or one".  With
 * MWMO_INPUTAVAILABLE a message that was already looked at counts too: without
 * it a program that peeks and then waits sleeps over its own messages. */
static DWORD qs217(DWORD q)                               /* the kinds of messages this system can be asked for */
{
    DWORD v = GetVersion(); int a = LOBYTE(LOWORD(v)); DWORD known = (v & 0x80000000UL) || a == 3 ? 0xFFUL : a == 4 || (a == 5 && !HIBYTE(LOWORD(v))) ? 0x1FFUL : 0xFFFFUL;
    if ((q & 0x100 /* QS_ALLPOSTMESSAGE */) && !(known & 0x100)) q |= QS_POSTMESSAGE;
    return q & known;
}
/* the same for the question what is waiting: Windows NT 3.1 answers 0 when it is asked for one kind it does not know.
 * GTK 3 asks for 4FFh (raw input, XP) before it takes any message: its windows never saw a key or a click. */
REXAPI DWORD WINAPI rex_GetQueueStatus(UINT q) { return GetQueueStatus((UINT)qs217(q)); }
void rexsh_drawn(void);                                  /* shimapi202.c */
REXAPI DWORD WINAPI rex_MsgWaitForMultipleObjectsEx(DWORD n, const HANDLE *h, DWORD ms, DWORD wake, DWORD fl)
{
    typedef DWORD (WINAPI *P)(DWORD, const HANDLE *, DWORD, DWORD, DWORD); P f = (P)rexl_proc("USER32.DLL", "MsgWaitForMultipleObjectsEx"); DWORD t0, left, r, s, k; HANDLE hs[MAXIMUM_WAIT_OBJECTS]; T217 *t = NULL; BOOL all = (fl & 1) != 0, own;
    wake = qs217(wake);
    if (f) {
        DWORD v = GetVersion();
        if (!(fl & 4) || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 4 || (fl & ~7UL)) return f(n, h, ms, wake, fl);
        if (!all && (HIWORD(GetQueueStatus(wake)) & wake)) {
            if ((fl & 2) && (SleepEx)(0, TRUE) == WAIT_IO_COMPLETION) return WAIT_IO_COMPLETION;
            if (n) { r = WaitForMultipleObjects(n, h, FALSE, 0); if (r == WAIT_FAILED || r < WAIT_OBJECT_0 + n || (r >= WAIT_ABANDONED_0 && r < WAIT_ABANDONED_0 + n)) return r; }
            return WAIT_OBJECT_0 + n;
        }
        return f(n, h, ms, wake, fl & 3);
    }
    if (n >= MAXIMUM_WAIT_OBJECTS || (n && !h) || (fl & ~7UL)) { SetLastError(ERROR_INVALID_PARAMETER); return WAIT_FAILED; }
    t0 = GetTickCount(); left = ms; own = rexsh_apc_own(); rexsh_drawn();
    for (k = 0; k < n; k++) hs[k] = h[k];
    if ((fl & 2 /* MWMO_ALERTABLE */) && own && !all && n < MAXIMUM_WAIT_OBJECTS - 2) {
        rexsh_apc_ready();
        lock217(); t = rec217(GetCurrentThreadId(), TRUE); if (t && !t->msg) t->msg = CreateEventA(NULL, FALSE, FALSE, NULL); unlock217();
        if (t && t->msg) hs[n] = t->msg; else t = NULL;
    }
    for (;;) {
        if ((fl & 2) && (own ? rex_SleepEx(0, TRUE) : (SleepEx)(0, TRUE)) == WAIT_IO_COMPLETION) return WAIT_IO_COMPLETION;
        if ((fl & 4 /* MWMO_INPUTAVAILABLE */) && !all && (HIWORD(GetQueueStatus(wake)) & wake)) {
            if (n) { r = WaitForMultipleObjects(n, hs, FALSE, 0); if (r < WAIT_OBJECT_0 + n || (r >= WAIT_ABANDONED_0 && r < WAIT_ABANDONED_0 + n)) return r; }
            return WAIT_OBJECT_0 + n;
        }
        /* a read that ends (ReadFileEx) cannot break this wait: it is looked for twenty times a second */
        s = (fl & 2) && left > 50 ? 50 : left;
        r = MsgWaitForMultipleObjects(n + (t ? 1 : 0), hs, all, s, wake);
        if (t && r == WAIT_OBJECT_0 + n) r = WAIT_TIMEOUT;                                      /* a call was queued: around again */
        else if (t && r == WAIT_OBJECT_0 + n + 1) return WAIT_OBJECT_0 + n;
        else if (r != WAIT_TIMEOUT) return all && r != WAIT_FAILED ? all217(r, n + 1) : r;
        if (ms != INFINITE) { DWORD g = GetTickCount() - t0; if (g >= ms) { if ((fl & 2) && (SleepEx)(0, TRUE) == WAIT_IO_COMPLETION) return WAIT_IO_COMPLETION; return WAIT_TIMEOUT; } left = ms - g; }
        else if (s == left && !t) return r;
    }
}

/* ---- the end of an overlapped transfer --------------------------------------------------
 * As later systems have it (Wine's kernel32 file test): the status decides, the
 * count is given for every transfer that is over, a pending one is not touched. */
DWORD WINAPI rex_RtlNtStatusToDosError(LONG st);                                                 /* shimapi11.c */
int rexsh_p9_is(HANDLE h);
BOOL WINAPI rex9_GetOverlappedResult(HANDLE h, LPOVERLAPPED ov, LPDWORD n, BOOL wait);           /* shimapi30.c: pipes of Windows 9x */
/* the Ex form waits first and looks then (Windows 8); a handle with its lowest
 * bit set asks for the old way: look first, and an end of the wait is no error */
static BOOL result217(HANDLE h, LPOVERLAPPED ov, LPDWORD n, DWORD ms, BOOL alert, int ex)
{
    ULONG_PTR st = PEND217; int old = !ex || ((ULONG_PTR)h & 1); DWORD r;
    if (!ov || !n) return no217(ERROR_INVALID_PARAMETER);
    if (old || !ms) st = *(volatile ULONG_PTR *)&ov->Internal;
    if (st == PEND217) {
        HANDLE w = (HANDLE)((ULONG_PTR)(ov->hEvent ? ov->hEvent : h) & ~(ULONG_PTR)3);
        if (!ms) return no217(ERROR_IO_INCOMPLETE);
        r = ex ? rex_WaitForSingleObjectEx(w, ms, alert) : WaitForSingleObject(w, ms);
        if (r == WAIT_FAILED) return FALSE;
        if (r && !(ex && old && r == WAIT_TIMEOUT)) return no217(r);                 /* WAIT_TIMEOUT, WAIT_IO_COMPLETION */
        st = *(volatile ULONG_PTR *)&ov->Internal;
    }
    *n = (DWORD)ov->InternalHigh;
    SetLastError(rex_RtlNtStatusToDosError((LONG)st));
    return (LONG)st >= 0;
}
BOOL rexsh_result_ex(HANDLE h, LPOVERLAPPED ov, LPDWORD n, DWORD ms, BOOL alert) { return result217(h, ov, n, ms, alert, TRUE); }
REXAPI BOOL WINAPI rex_GetOverlappedResult(HANDLE h, LPOVERLAPPED ov, LPDWORD n, BOOL wait)
{
    if (GetVersion() & 0x80000000UL) return rex9_GetOverlappedResult(h, ov, n, wait);
    return result217(h, ov, n, wait ? INFINITE : 0, FALSE, FALSE);
}
