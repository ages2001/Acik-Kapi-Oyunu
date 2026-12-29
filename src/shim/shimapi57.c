/*
 * shimapi57.c - RetroExtender shim, batch 57: asynchronous transfers on REXSHIM's own completion ports; cancelling them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   kernel32  CancelIo CancelIoEx (shimapi11.c and shimapi9.c had them)
 *   ntdll     NtCancelIoFileEx
 *
 * Windows NT 3.1 has overlapped files and pipes but no completion ports; the
 * ports of shimapi11.c are queues of packets.  A transfer on a handle that
 * belongs to one was begun by the program's thread with an event of REXSHIM's,
 * and a watcher thread waited for up to 63 such events.  Two things of today's
 * systems could not be had that way:
 *
 *   - CancelIoEx ends the transfers of every thread, or the one asked for.
 *     NT's call, NtCancelIoFile, reaches those of the thread that calls it.
 *   - from Windows Vista on a transfer on a port goes on when the thread that
 *     began it ends; NT ends it with the thread.
 *
 * So one thread of REXSHIM's begins them all.  The program's call puts the
 * request into its list and has "pending" for an answer at once; the thread
 * begins it with the native call and a completion routine (NtReadFile and the
 * others have had one since NT 3.1), which queues the packet.  A transfer
 * that was cancelled only because it is on the same handle as the one meant
 * is begun again, unseen.
 *
 * Requests that must answer at once - ConnectNamedPipe says "connected
 * already", a control code "never heard of it" - wait until they were begun.
 *
 * Transfers without a port (an event, or the handle itself) are begun by the
 * program's thread as ever.  Who began the last thousand of them is written
 * down, so that CancelIoEx of another thread can send NtCancelIoFile there as
 * an asynchronous call; it runs when that thread waits alertably.  Where it
 * does not, the answer is ERROR_NOT_FOUND, never a success.
 *
 * Measured on NT 3.1 with Wine's kernel32 pipe test: a server that cancels its
 * own ConnectNamedPipe waited for ever, because CancelIo said "done" and did
 * nothing.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "shimovl.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
#define PENDING57 0x103L
#define CANCELLED57 ((LONG)0xC0000120L)
#define BAD57(st) (((ULONG)(st) >> 30) == 3)                                  /* NT_ERROR: no completion routine for a request that failed at once */
typedef struct { LONG st; ULONG_PTR inf; } IO57;                               /* IO_STATUS_BLOCK: what an OVERLAPPED begins with */
typedef void (NTAPI *APC57)(void *, IO57 *, ULONG);
typedef LONG (NTAPI *RW57)(HANDLE, HANDLE, APC57, void *, IO57 *, void *, ULONG, LARGE_INTEGER *, ULONG *);
typedef LONG (NTAPI *CTL57)(HANDLE, HANDLE, APC57, void *, IO57 *, ULONG, void *, ULONG, void *, ULONG);
typedef LONG (NTAPI *CAN57)(HANDLE, IO57 *);

int rexsh_port_find(HANDLE h, void **port, ULONG_PTR *key);                    /* shimapi11.c */
void rexsh_port_queue(void *port, DWORD bytes, ULONG_PTR key, LPOVERLAPPED ov, DWORD err);
ULONG WINAPI rex_RtlNtStatusToDosError(LONG s);
int rexsh_rdc_cancel(HANDLE h);                                                /* shimapi42.c: a watched folder */
int rexsh_sock_cancel(HANDLE h, LPOVERLAPPED ov);                              /* shimapi183.c: a socket */
int rexsh_p9_cancel(HANDLE h, LPOVERLAPPED ov, int all); int rexsh_p9_known(HANDLE h);       /* shimapi30.c: pipes of Windows 9x */
int rexsh_apc_own(void); int rexsh_apc_put3(DWORD tid, void *fn, ULONG_PTR a, ULONG_PTR b, ULONG_PTR c);     /* shimapi217.c */
HANDLE WINAPI rex_OpenThread(DWORD acc, BOOL inh, DWORD tid); BOOL WINAPI rex_GetHandleInformation(HANDLE h, LPDWORD f);

enum { IO_READ, IO_WRITE, IO_LISTEN, IO_DEV, IO_FS, IO_CANCEL };              /* (the first three: shimapi26.c, shimapi30.c name them too) */
typedef struct RQ57 {
    struct RQ57 *next; HANDLE h; int kind, cancel; DWORD tid;                  /* cancel: 1 meant, 2 hit by the way */
    void *in, *out; DWORD nin, nout, code; LPOVERLAPPED ov; void *port; ULONG_PTR key;
    HANDLE told; volatile LONG *pst; DWORD *pn;                                /* somebody waits for its beginning */
    DWORD piece, all; IO57 io;                                                 /* a large transfer past the cache that is done in pieces: their size, what is done, the piece's own result */
} RQ57;
static RQ57 *g_q, *g_qt, *g_run;                                               /* to be begun, in order; begun */
static CRITICAL_SECTION g_cs57; static LONG g_i57; static HANDLE g_wake57; static volatile LONG g_up57;
static RW57 g_read, g_write; static CTL57 g_fs, g_dev; static CAN57 g_can;
static void lock57(void) { rexl_cs_once(&g_i57, &g_cs57); EnterCriticalSection(&g_cs57); }
#define unlock57() LeaveCriticalSection(&g_cs57)
static BOOL no57(DWORD e) { SetLastError(e); return FALSE; }

static void native57(void)
{
    if (g_can) return;
    g_read = (RW57)rexl_proc("NTDLL.DLL", "NtReadFile"); g_write = (RW57)rexl_proc("NTDLL.DLL", "NtWriteFile");
    g_fs = (CTL57)rexl_proc("NTDLL.DLL", "NtFsControlFile"); g_dev = (CTL57)rexl_proc("NTDLL.DLL", "NtDeviceIoControlFile"); g_can = (CAN57)rexl_proc("NTDLL.DLL", "NtCancelIoFile");
}
static void put57(RQ57 *r) { r->next = NULL; if (g_qt) g_qt->next = r; else g_q = r; g_qt = r; }                    /* (inside the lock) */
static void packet57(RQ57 *r, LONG st, DWORD n)                                                                      /* its end; outside of the lock */
{
    rexsh_port_queue(r->port, n, r->key, r->ov, st ? rex_RtlNtStatusToDosError(st) : 0);
    HeapFree(GetProcessHeap(), 0, r);
}
/* never begun: its handle was closed, or it was cancelled before */
static void aborted57(RQ57 *r)
{
    HANDLE ev = r->ov->hEvent;
    r->ov->InternalHigh = 0; r->ov->Internal = (DWORD)CANCELLED57;
    if (ev) SetEvent(ev);
    packet57(r, CANCELLED57, 0);
}
static void begin57(RQ57 *r); static int g_later57;                            /* some wait for the end of others */
/* A transfer past the cache has its whole buffer locked in memory, and Windows NT 3.1 has a limit for that of about a
 * megabyte at a time for all of them together (ERROR_INVALID_USER_BUFFER; DiskSpd, CrystalDiskMark's "SEQ1M", has eight such on
 * their way).  Later systems take them: such a one goes on in pieces, one behind the other, and is one packet all the same. */
static DWORD total57(const RQ57 *r) { return r->kind == IO_READ ? r->nout : r->nin; }
static DWORD size57(const RQ57 *r) { DWORD n = total57(r) - r->all; return n > r->piece ? r->piece : n; }
static int smaller57(RQ57 *r, LONG st)                                                                               /* 1: try it again with r->piece */
{
    if ((r->kind != IO_READ && r->kind != IO_WRITE) || (st != (LONG)0xC00000E8L && st != (LONG)0xC000009AL && st != (LONG)0xC00000A1L && st != (LONG)0xC0000017L)) return 0;
    if (total57(r) <= 0x10000UL || r->ov->OffsetHigh == 0xFFFFFFFFUL || r->piece == 0x10000UL) return 0;
    r->piece = r->piece ? r->piece / 2 : 0x40000UL; if (r->piece < 0x10000UL) r->piece = 0x10000UL;
    return 1;
}
static void whole57(RQ57 *r, LONG st)                                                                                /* the last piece is there; outside of the lock */
{
    HANDLE ev = r->ov->hEvent; DWORD n = r->all;
    r->ov->InternalHigh = n; r->ov->Internal = (DWORD)st;
    if (ev) SetEvent(ev);
    packet57(r, st, n);
}
/* the completion routine: runs in the thread below, in its alertable wait */
static void NTAPI done57(void *ctx, IO57 *io, ULONG res)
{
    RQ57 *r = (RQ57 *)ctx, **p; LONG st = io->st; DWORD n = (DWORD)io->inf;
    (void)res;
    lock57();
    for (p = &g_run; *p; p = &(*p)->next) if (*p == r) { *p = r->next; break; }
    if (st == CANCELLED57 && r->cancel == 2) { r->cancel = 0; begin57(r); unlock57(); return; }
    if (r->piece) {
        DWORD k = size57(r);
        if (st >= 0) r->all += n;
        if (st >= 0 && n == k && r->all < total57(r)) { begin57(r); unlock57(); return; }
        if (st == (LONG)0xC0000011L /* the end of the file */ && r->all) st = 0;
        unlock57();
        whole57(r, st);
        return;
    }
    unlock57();
    packet57(r, st, n);
}
static void begin57(RQ57 *r)                                                                                         /* in the lock, in the thread */
{
    LONG st = (LONG)0xC0000002L; LARGE_INTEGER off; IO57 *io = (IO57 *)&r->ov->Internal; HANDLE ev = r->ov->hEvent;
    off.LowPart = r->ov->Offset; off.HighPart = (LONG)r->ov->OffsetHigh;
    r->ov->Internal = PENDING57; r->ov->InternalHigh = 0;
    r->next = g_run; g_run = r;
again:
    if (r->piece) {
        DWORD k = size57(r);
        off.LowPart = r->ov->Offset + r->all; off.HighPart = (LONG)r->ov->OffsetHigh + (off.LowPart < r->ov->Offset);
        st = r->kind == IO_READ ? g_read(r->h, NULL, done57, r, &r->io, (BYTE *)r->out + r->all, k, &off, NULL) : g_write(r->h, NULL, done57, r, &r->io, (BYTE *)r->in + r->all, k, &off, NULL);
    } else switch (r->kind) {
    case IO_READ: st = g_read(r->h, ev, done57, r, io, r->out, r->nout, &off, NULL); break;
    case IO_WRITE: st = g_write(r->h, ev, done57, r, io, r->in, r->nin, &off, NULL); break;
    case IO_LISTEN: st = g_fs(r->h, ev, done57, r, io, 0x110008UL /* FSCTL_PIPE_LISTEN */, NULL, 0, NULL, 0); break;
    case IO_FS: st = g_fs(r->h, ev, done57, r, io, r->code, r->in, r->nin, r->out, r->nout); break;
    case IO_DEV: st = g_dev(r->h, ev, done57, r, io, r->code, r->in, r->nin, r->out, r->nout); break;
    }
    if (BAD57(st) && smaller57(r, st)) { r->ov->Internal = PENDING57; goto again; }
    if (BAD57(st) && r->piece) {                                               /* (with 64 KB, too: as many are on their way as the system takes - this one waits for its turn) */
        RQ57 *o; for (o = g_run; o; o = o->next) if (o != r) break;
        g_run = r->next;
        if (o && (st == (LONG)0xC00000E8L || st == (LONG)0xC000009AL || st == (LONG)0xC00000A1L || st == (LONG)0xC0000017L)) { put57(r); g_later57 = 1; return; }
        if (st == (LONG)0xC0000011L && r->all) st = 0;
        whole57(r, st);
        return;
    }
    if (r->told) {
        HANDLE t = r->told; int bad = BAD57(st);
        if (r->pn && st != PENDING57 && !bad) *r->pn = (DWORD)io->inf;
        *r->pst = st; r->told = NULL; r->pst = NULL; r->pn = NULL;
        if (bad) { g_run = r->next; r->ov->Internal = (DWORD)st; HeapFree(GetProcessHeap(), 0, r); }                 /* the caller hears of it, no packet */
        SetEvent(t);
    } else if (BAD57(st)) {
        g_run = r->next; if (st == (LONG)0xC0000008L) st = CANCELLED57;
        r->ov->Internal = (DWORD)st; if (ev) SetEvent(ev);
        packet57(r, st, 0);
    }
}
static DWORD WINAPI thread57(LPVOID arg)
{
    (void)arg;
    for (;;) {
        RQ57 *r;
        lock57(); g_later57 = 0;
        while (!g_later57 && (r = g_q) != NULL) {
            g_q = r->next; if (!g_q) g_qt = NULL;
            if (r->kind != IO_CANCEL) begin57(r);                              /* in the lock: CloseHandle waits, so the handle is the one meant */
            else { IO57 io; HANDLE h = r->h; unlock57(); HeapFree(GetProcessHeap(), 0, r); g_can(h, &io); lock57(); }
        }
        unlock57();
        WaitForSingleObjectEx(g_wake57, INFINITE, TRUE);
    }
}
static int up57(void)
{
    if (g_up57 > 0) return 1;
    if (g_up57 < 0) return 0;
    lock57();
    if (!g_up57) {
        DWORD tid; HANDLE t = NULL;
        native57();
        if (g_read && g_write && g_fs && g_dev && g_can && (g_wake57 = CreateEventA(NULL, FALSE, FALSE, NULL)) != NULL) t = CreateThread(NULL, 0x4000, thread57, NULL, 0, &tid);
        if (t) { SetThreadPriority(t, THREAD_PRIORITY_ABOVE_NORMAL); CloseHandle(t); }
        g_up57 = t ? 1 : -1;
    }
    unlock57();
    return g_up57 > 0;
}
/* What a pipe says at once, before anything is begun: a read or write on one
 * that is not connected, or whose other end is gone, fails in the call itself
 * and queues no packet (Wine's pipe test; servers go by it).  0: go on. */
static DWORD pipe57(HANDLE h, int kind)
{
    typedef LONG (NTAPI *Q)(HANDLE, IO57 *, void *, ULONG, ULONG); static Q q; IO57 io; ULONG p[10];
    if (!q) q = (Q)rexl_proc("NTDLL.DLL", "NtQueryInformationFile");
    if (!q || q(h, &io, p, sizeof p, 24 /* FilePipeLocalInformation */) < 0) return 0;                               /* (no pipe) */
    switch (p[8] /* NamedPipeState */) {
    case 1: return ERROR_PIPE_NOT_CONNECTED;
    case 2: return ERROR_PIPE_LISTENING;
    case 4: return kind == IO_WRITE ? ERROR_NO_DATA : p[5] /* ReadDataAvailable */ ? 0 : ERROR_BROKEN_PIPE;          /* the other end is closed */
    }
    return 0;
}
/* A request on a handle of one of REXSHIM's ports: 1 = taken, *ret and the last
 * error are the call's; 0 = the handle has no port.  kind: IO_READ (out, nout),
 * IO_WRITE (in, nin), IO_LISTEN, IO_DEV / IO_FS (code and both). */
int rexsh_port_io(int kind, HANDLE h, void *in, DWORD nin, void *out, DWORD nout, DWORD code, LPOVERLAPPED ov, DWORD *got, BOOL *ret)
{
    void *port; ULONG_PTR key; RQ57 *r; volatile LONG st = PENDING57; HANDLE told = NULL;
    if (!ov || rexovl_noport(h, ov->hEvent) || !rexsh_port_find(h, &port, &key) || !up57()) return 0;
    ov->Internal = PENDING57;
    if (kind == IO_READ || kind == IO_WRITE) { DWORD e = pipe57(h, kind); if (e) { *ret = no57(e); return 1; } }
    r = (RQ57 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *r);
    if (!r) { *ret = no57(ERROR_NOT_ENOUGH_MEMORY); return 1; }
    if (kind != IO_READ && kind != IO_WRITE) told = CreateEventA(NULL, TRUE, FALSE, NULL);
    r->h = h; r->kind = kind; r->tid = GetCurrentThreadId(); r->in = in; r->nin = nin; r->out = out; r->nout = nout; r->code = code; r->ov = ov; r->port = port; r->key = key;
    r->told = told; r->pst = &st; r->pn = got;
    ov->Internal = PENDING57; ov->InternalHigh = 0;
    if (ov->hEvent) ResetEvent(ov->hEvent);                                    /* before anybody waits for it */
    lock57(); put57(r); unlock57();
    SetEvent(g_wake57);
    if (told) {
        LONG s;
        WaitForSingleObject(told, INFINITE); CloseHandle(told);
        s = st;
        if (s != PENDING57) { *ret = !BAD57(s); SetLastError(s ? rex_RtlNtStatusToDosError(s) : 0); if (*ret && s) *ret = FALSE; return 1; }
    }
    *ret = no57(ERROR_IO_PENDING);
    return 1;
}
/* the handle is about to be closed: what was not begun never will be, and nothing of it is in work when this returns */
void rexsh_io_closed(HANDLE h)
{
    RQ57 **p, *r, *gone = NULL;
    if (g_up57 <= 0) return;
    lock57();
    for (p = &g_q; (r = *p) != NULL; ) if (r->h == h) { *p = r->next; r->next = gone; gone = r; } else p = &r->next;
    for (g_qt = g_q; g_qt && g_qt->next; g_qt = g_qt->next) ;
    unlock57();
    while ((r = gone) != NULL) {
        gone = r->next;
        if (r->kind == IO_CANCEL) HeapFree(GetProcessHeap(), 0, r);
        else if (r->told) { *r->pst = (LONG)0xC0000008L; SetEvent(r->told); HeapFree(GetProcessHeap(), 0, r); }
        else aborted57(r);
    }
}
/* ov NULL: all of the handle; tid 0: of every thread.  The number found. */
static int cancel57(HANDLE h, LPOVERLAPPED ov, DWORD tid)
{
    RQ57 **p, *r, *gone = NULL; int n = 0, run = 0;
    if (g_up57 <= 0) return 0;
    lock57();
    for (p = &g_q; (r = *p) != NULL; ) if (r->h == h && r->kind != IO_CANCEL && !r->told && (!ov || r->ov == ov) && (!tid || r->tid == tid)) { *p = r->next; r->next = gone; gone = r; n++; } else p = &r->next;
    for (g_qt = g_q; g_qt && g_qt->next; g_qt = g_qt->next) ;
    for (r = g_run; r; r = r->next) if (r->h == h && (!ov || r->ov == ov) && (!tid || r->tid == tid)) { r->cancel = 1; run++; }
    if (run) {
        RQ57 *c = (RQ57 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *c);
        for (r = g_run; r; r = r->next) if (r->h == h && !r->cancel) r->cancel = 2;
        if (c) { c->kind = IO_CANCEL; c->h = h; put57(c); n += run; }
    }
    unlock57();
    if (run) SetEvent(g_wake57);
    while ((r = gone) != NULL) { gone = r->next; aborted57(r); }
    return n;
}

/* ---- transfers without a port: who began them ------------------------------------------------- */
typedef struct { HANDLE h; LPOVERLAPPED ov; DWORD tid; } GO57;
#define NGO57 1024
static GO57 g_go[NGO57]; static LONG g_ngo;
/* (called where such a call ended with ERROR_IO_PENDING; the last error stays) */
void rexsh_io_going(HANDLE h, LPOVERLAPPED ov) { GO57 *g = &g_go[(DWORD)rexl_add(&g_ngo, 1) & (NGO57 - 1)]; g->h = NULL; g->ov = ov; g->tid = GetCurrentThreadId(); g->h = h; }
static int pend57(LPOVERLAPPED ov) { return !IsBadReadPtr(ov, sizeof *ov) && *(volatile DWORD *)&ov->Internal == PENDING57; }
static void NTAPI there57(ULONG_PTR h, ULONG_PTR b, ULONG_PTR c) { IO57 io; (void)b; (void)c; g_can((HANDLE)h, &io); }
static int send57(DWORD tid, HANDLE h)
{
    typedef LONG (NTAPI *Q)(HANDLE, void *, ULONG_PTR, ULONG_PTR, ULONG_PTR); Q q; HANDLE t; LONG st = -1;
    if (rexsh_apc_own()) return rexsh_apc_put3(tid, (void *)there57, (ULONG_PTR)h, 0, 0);
    q = (Q)rexl_proc("NTDLL.DLL", "NtQueueApcThread"); t = q ? rex_OpenThread(THREAD_SET_CONTEXT, FALSE, tid) : NULL;
    if (t) { st = q(t, (void *)there57, (ULONG_PTR)h, 0, 0); CloseHandle(t); }
    return st >= 0;
}
/* 1: something was cancelled; 0: nothing found that could be */
static int plain57(HANDLE h, LPOVERLAPPED ov)
{
    IO57 io; DWORD me = GetCurrentThreadId(), tids[16], i, n = 0, k; int mine = 0, was = 0;
    if (ov && !pend57(ov)) return 0;
    for (i = 0; i < NGO57; i++) {
        GO57 g = g_go[i];
        if (g.h != h || !g.ov || (ov && g.ov != ov) || !pend57(g.ov)) continue;
        was++; if (g.tid == me) { mine++; continue; }
        for (k = 0; k < n && tids[k] != g.tid; k++) ;
        if (k == n && n < 16) tids[n++] = g.tid;
    }
    if (mine || !was) { if (g_can(h, &io) < 0) return 0; }                     /* (no note of it: one of this thread, begun by a call that does not come by here) */
    if (ov ? !pend57(ov) : mine != 0) return 1;
    for (k = 0, i = 0; k < n; k++) i += (DWORD)send57(tids[k], h);
    if (!i) return 0;
    for (k = 0; k < 20; k++) {
        Sleep(k < 3 ? 1 : 10);
        if (ov) { if (!pend57(ov)) return 1; }
        else for (i = 0, was = 0; i < NGO57; i++) { GO57 g = g_go[i]; if (g.h == h && g.ov) { if (pend57(g.ov)) { was++; break; } } }
        if (!ov && !was) return 1;
    }
    return 0;                                                                  /* that thread waits for something else */
}
REXAPI BOOL WINAPI rex_CancelIo(HANDLE h)
{
    typedef BOOL (WINAPI *P)(HANDLE); P f = (P)rexl_proc("KERNEL32.DLL", "CancelIo"); IO57 io; LONG st;
    if (rexsh_rdc_cancel(h)) return TRUE;
    if (rexsh_sock_cancel(h, NULL)) return TRUE;
    if (GetVersion() & 0x80000000UL) {                                         /* a named pipe of ours: its pending transfers end as aborted */
        if (rexsh_p9_cancel(h, NULL, 0) || rexsh_p9_known(h)) return TRUE;
        return f ? f(h) : TRUE;                                                /* (Windows 95 has no transfer that could be pending, but on a serial port) */
    }
    cancel57(h, NULL, GetCurrentThreadId());
    if (f) return f(h);
    native57(); if (!g_can) return no57(ERROR_CALL_NOT_IMPLEMENTED);
    st = g_can(h, &io); if (st >= 0) return TRUE;
    return no57(rex_RtlNtStatusToDosError(st));
}
REXAPI BOOL WINAPI rex_CancelIoEx(HANDLE h, LPOVERLAPPED ov)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPOVERLAPPED); typedef BOOL (WINAPI *PO)(HANDLE); P f = (P)rexl_proc("KERNEL32.DLL", "CancelIoEx"); DWORD fl;
    if (f) return f(h, ov);
    if (rexsh_rdc_cancel(h)) return TRUE;
    if (rexsh_sock_cancel(h, ov)) return TRUE;
    if (GetVersion() & 0x80000000UL) {
        PO o = (PO)rexl_proc("KERNEL32.DLL", "CancelIo");
        if (rexsh_p9_cancel(h, ov, 1)) return TRUE;
        if (rexsh_p9_known(h) || !o) return no57(ERROR_NOT_FOUND);
        return o(h);
    }
    if (cancel57(h, ov, 0)) return TRUE;
    native57(); if (!g_can) return no57(ERROR_CALL_NOT_IMPLEMENTED);
    if (!rex_GetHandleInformation(h, &fl)) return no57(ERROR_INVALID_HANDLE);
    return plain57(h, ov) ? TRUE : no57(ERROR_NOT_FOUND);
}
int rexsh_afd_cancel(HANDLE h, void *io, LONG *st);      /* shimapi264.c: polls of \Device\Afd */
REXAPI LONG WINAPI rex_NtCancelIoFileEx(HANDLE h, IO57 *which, IO57 *out)
{   /* the request's status block is the beginning of the OVERLAPPED */
    typedef LONG (NTAPI *P)(HANDLE, IO57 *, IO57 *); P f = (P)rexl_proc("NTDLL.DLL", "NtCancelIoFileEx"); LONG st;
    if (rexsh_afd_cancel(h, which, &st)) { if (out) { out->st = st; out->inf = 0; } return st; }
    if (f) return f(h, which, out);
    st = rex_CancelIoEx(h, (LPOVERLAPPED)which) ? 0 : GetLastError() == ERROR_INVALID_HANDLE ? (LONG)0xC0000008L : (LONG)0xC0000225L;        /* STATUS_NOT_FOUND */
    if (out) { out->st = st; out->inf = 0; }
    return st;
}
