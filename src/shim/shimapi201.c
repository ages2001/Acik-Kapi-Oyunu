/*
 * shimapi201.c - RetroExtender shim, batch 201: the thread pool of Windows Vista, whole
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Until now REXSHIM had work, timer and wait objects only, each armed timer
 * and each wait with a thread of its own; pools, cleanup groups and I/O
 * objects were "not available" - a program that makes its own pool (.NET,
 * the Windows Runtime's support library, Chromium, Office) got none.
 *
 *   kernel32  CreateThreadpool CloseThreadpool SetThreadpoolThreadMaximum
 *             SetThreadpoolThreadMinimum Set- QueryThreadpoolStackInformation
 *             CreateThreadpoolCleanupGroup CloseThreadpoolCleanupGroup(Members)
 *             Create- Submit- WaitFor- CloseThreadpoolWork TrySubmitThreadpoolCallback
 *             Create- Set- Is...Set WaitFor- CloseThreadpoolTimer SetThreadpoolTimerEx
 *             Create- Set- WaitFor- CloseThreadpoolWait SetThreadpoolWaitEx
 *             Create- Start- Cancel- WaitFor- CloseThreadpoolIo
 *             SetEvent- ReleaseSemaphore- ReleaseMutex- LeaveCriticalSection-
 *             FreeLibraryWhenCallbackReturns CallbackMayRunLong
 *             DisassociateCurrentThreadFromCallback
 *             RegisterWaitForSingleObject UnregisterWait(Ex)
 *             BindIoCompletionCallback (all three Windows 2000)
 *   ntdll     the Tp... functions behind them
 *
 * How it works: worker threads per pool (up to 500, one to begin with, gone
 * after half a minute without work), one thread for all timers, one for each
 * 63 waits, one for all I/O objects at a completion port.  Due times count
 * from the tick counter, so setting the clock moves no timer.
 *
 * The way objects, groups and pools hold on to each other is that of Wine's
 * dlls/ntdll/threadpool.c (Copyright 2008 Robert Shearman, 2014-2016 Sebastian
 * Lackner, Michael Mueller; GNU LGPL 2.1 or later), written anew for systems
 * without NT's newer services.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
void rexsh_fls_thread(void);                             /* shimapi208.c */
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);         /* shimapi25.c */
REXAPI ULONGLONG WINAPI rex_GetTickCount64(void);
int rexsh_park(const void *addr, int (*still)(void *), void *ctx, DWORD ms);      /* shimapi2.c */
int rexsh_unpark(const void *addr, int max);
HANDLE WINAPI rex_CreateIoCompletionPort(HANDLE file, HANDLE port, ULONG_PTR key, DWORD conc);       /* shimapi11.c */
BOOL WINAPI rex_GetQueuedCompletionStatus(HANDLE port, LPDWORD bytes, PULONG_PTR key, LPOVERLAPPED *ov, DWORD ms);
BOOL WINAPI rex_PostQueuedCompletionStatus(HANDLE port, DWORD bytes, ULONG_PTR key, LPOVERLAPPED ov);

#define NEVER201   (((ULONGLONG)0x7FFFFFFFUL << 32) | 0xFFFFFFFFUL)
#define IDLE201    30000                                 /* a worker thread without work ends after this */
#define WAITS201   63                                    /* and one event of the thread's own */
#define ST_INVALID ((LONG)0xC000000DL)
#define ST_NOMEM   ((LONG)0xC0000017L)
#define ST_FAILED  ((LONG)0xC0000001L)
#define ST_THREADS ((LONG)0xC0000129L)                   /* STATUS_TOO_MANY_THREADS */

/* ---- lists ----------------------------------------------------------------------- */
typedef struct L201 { struct L201 *n, *p; } L201;
static void l_init(L201 *h) { h->n = h->p = h; }
static void l_del(L201 *e) { e->p->n = e->n; e->n->p = e->p; }
static void l_before(L201 *at, L201 *e) { e->n = at; e->p = at->p; at->p->n = e; at->p = e; }        /* before the head = at the end */
#define OF201(e, f) ((OB201 *)((BYTE *)(e) - (size_t)&((OB201 *)0)->f))

/* ---- a condition variable that goes with a critical section ------------------------- */
typedef struct { volatile LONG seq; } CV201;
typedef struct { volatile LONG *p; LONG v; } EQ201;
static int eq201(void *c) { EQ201 *e = (EQ201 *)c; return *e->p == e->v; }
static int cv_wait(CV201 *c, CRITICAL_SECTION *cs, DWORD ms)       /* 0 = the time is over */
{
    EQ201 e; int r;
    e.p = &c->seq; e.v = c->seq;                         /* (read with the section held: every wake-up from here on counts) */
    LeaveCriticalSection(cs);
    r = rexsh_park((const void *)c, eq201, &e, ms);
    if (r == 3) { Sleep(ms < 10 ? ms : 10); r = 1; }
    EnterCriticalSection(cs);
    return r != 2;
}
static void cv_one(CV201 *c) { rexl_add(&c->seq, 1); rexsh_unpark((const void *)c, 1); }
static void cv_all(CV201 *c) { rexl_add(&c->seq, 1); rexsh_unpark((const void *)c, 0x7FFFFFFF); }

/* ---- what there is --------------------------------------------------------------------- */
typedef struct {                                         /* TP_CALLBACK_ENVIRON, the program's */
    DWORD Version; PVOID Pool, Group, GroupCancel, RaceDll, ActCtx, Final; DWORD Flags;
    DWORD Priority, Size;                                /* version 3 (Windows 7) */
} ENV201;
typedef struct {
    LONG ref; CRITICAL_SECTION cs; int down;
    L201 q[3];                                           /* objects with work, by priority: high, normal, low */
    CV201 news; int objs, max, min, threads, busy, keep;
    SIZE_T reserve, commit;
} PO201;
typedef struct { LONG ref; CRITICAL_SECTION cs; int down; L201 members; } GR201;
enum { SIMPLE201, WORK201, TIMER201, WAIT201, IO201 };
typedef struct { LPOVERLAPPED ov; DWORD err, bytes; } CO201;
struct BU201;
typedef struct {
    DWORD magic; LONG ref; int down, type;
    PO201 *pool; GR201 *group; PVOID ctx, cb, cancel, final, act; HMODULE dll; int longrun, prio;
    L201 ge; int member;                                 /* (the group's section) */
    L201 pe; CV201 done, gdone; int pending, running, assoc;       /* (the pool's section) */
    /* timer: (g_tm.cs) */
    L201 te; int tpend, tset; ULONGLONG due; DWORD period, window;
    /* wait: (g_wq.cs) */
    struct BU201 *bucket; L201 we; int wpend; ULONGLONG wdue; HANDLE h, dup; LONG serial, sig;
    /* I/O: (the pool's section) */
    int iopend, ioskip, ioclose, nco, mco; CO201 *co;
    int nt;                                              /* made by ntdll's function: its callback gets an IO_STATUS_BLOCK */
    HANDLE gone; PVOID own;                              /* set when the object goes (UnregisterWaitEx); memory that goes with it */
} OB201;
#define MAGIC201 0x4A424F54UL                            /* "TOBJ" */
typedef struct {                                         /* what a callback gets as its instance */
    OB201 *o; DWORD tid; int assoc, longrun;
    CRITICAL_SECTION *cs; HANDLE mutex, sem, ev; LONG semn; HMODULE lib;
} IN201;
typedef struct BU201 { L201 be, reserved, waiting; int objs; HANDLE news; } BU201;

static struct { CRITICAL_SECTION cs; LONG ini; int objs, thread; L201 list; CV201 news; } g_tm;
static struct { CRITICAL_SECTION cs; LONG ini; int n; L201 list; } g_wq;
static struct { CRITICAL_SECTION cs; LONG ini; int objs, thread; HANDLE port; CV201 news; } g_io;
static PO201 *g_def; static CRITICAL_SECTION g_defcs; static LONG g_defini;

static void *new201(SIZE_T n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void free201(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
typedef struct { LPTHREAD_START_ROUTINE fn; void *arg; } BG201;
static DWORD WINAPI begin201(LPVOID p)                   /* what is kept for a thread goes before the loader is asked about its end */
{ BG201 b = *(BG201 *)p; DWORD r; free201(p); r = b.fn(b.arg); rexsh_fls_thread(); return r; }
static int start201(LPTHREAD_START_ROUTINE fn, void *arg, SIZE_T reserve)
{
    DWORD id; HANDLE t; BG201 *b = (BG201 *)new201(sizeof *b); if (!b) return 0;
    b->fn = fn; b->arg = arg; t = CreateThread(NULL, reserve, begin201, b, 0, &id);
    if (!t) { free201(b); return 0; }
    CloseHandle(t);
    return 1;
}
static void lock_q(CRITICAL_SECTION *cs, LONG *ini, L201 *list)    /* the global sections and their lists begin here */
{
    rexl_cs_once(ini, cs);
    EnterCriticalSection(cs);
    if (list && !list->n) l_init(list);
}
#define LOCK_TM() lock_q(&g_tm.cs, &g_tm.ini, &g_tm.list)
#define LOCK_WQ() lock_q(&g_wq.cs, &g_wq.ini, &g_wq.list)
#define LOCK_IO() lock_q(&g_io.cs, &g_io.ini, NULL)

static DWORD WINAPI worker201(LPVOID p);
static DWORD WINAPI timers201(LPVOID p);
static DWORD WINAPI waits201(LPVOID p);
static DWORD WINAPI iothread201(LPVOID p);
static int ob_release(OB201 *o);
struct BI201; static void bound201(struct BI201 *b, DWORD err, DWORD n, LPOVERLAPPED ov);

/* ---- pools --------------------------------------------------------------------------------- */
static LONG po_new(PO201 **out)
{
    PO201 *p = (PO201 *)new201(sizeof *p); int i;
    if (!p) return ST_NOMEM;
    p->ref = 1; p->max = 500;
    InitializeCriticalSection(&p->cs);
    for (i = 0; i < 3; i++) l_init(&p->q[i]);
    *out = p;
    return 0;
}
static void po_release(PO201 *p)
{
    if (rexl_add(&p->ref, -1)) return;
    DeleteCriticalSection(&p->cs);
    free201(p);
}
static int po_thread(PO201 *p)                           /* (its section held) */
{
    rexl_add(&p->ref, 1);
    if (!start201(worker201, p, p->commit)) { rexl_add(&p->ref, -1); return 0; }
    p->threads++;
    return 1;
}
/* the pool an environment names, or the process' own, with a thread in it */
static LONG po_lock(PO201 **out, const ENV201 *e)
{
    PO201 *p = NULL; LONG st = 0;
    if (e) {
        if (e->Version == 3 && e->Priority > 2) return ST_INVALID;
        p = (PO201 *)e->Pool;
    }
    if (!p) {
        rexl_cs_once(&g_defini, &g_defcs);
        EnterCriticalSection(&g_defcs);
        if (!g_def) st = po_new(&g_def);
        LeaveCriticalSection(&g_defcs);
        if (st) return st;
        p = g_def;
    }
    EnterCriticalSection(&p->cs);
    if (!p->threads && !po_thread(p)) st = ST_NOMEM;
    if (!st) { rexl_add(&p->ref, 1); p->objs++; if (e && (e->Flags & 2)) p->keep = 1; }        /* persistent threads asked for */
    LeaveCriticalSection(&p->cs);
    if (!st) *out = p;
    return st;
}
static void po_unlock(PO201 *p)
{
    EnterCriticalSection(&p->cs); p->objs--; LeaveCriticalSection(&p->cs);
    po_release(p);
}

/* ---- groups ----------------------------------------------------------------------------------- */
static void gr_release(GR201 *g)
{
    if (rexl_add(&g->ref, -1)) return;
    DeleteCriticalSection(&g->cs);
    free201(g);
}

/* ---- objects: queueing, waiting, ending ----------------------------------------------------------- */
static void ob_queue(OB201 *o) { o->pool->busy++; l_before(&o->pool->q[o->prio], &o->pe); }
static void ob_submit(OB201 *o, int signaled)
{
    PO201 *p = o->pool; int made = 0;
    EnterCriticalSection(&p->cs);
    if (p->busy >= p->threads && p->threads < p->max) made = po_thread(p);
    rexl_add(&o->ref, 1);
    if (!o->pending++) ob_queue(o);
    if (o->type == WAIT201 && signaled) o->sig++;
    if (!made) cv_one(&p->news);
    LeaveCriticalSection(&p->cs);
}
static void ob_cancel(OB201 *o)
{
    PO201 *p = o->pool; int n = 0;
    EnterCriticalSection(&p->cs);
    if (o->pending) { n = o->pending; o->pending = 0; l_del(&o->pe); p->busy--; if (o->type == WAIT201) o->sig = 0; o->nco = o->type == IO201 ? 0 : o->nco; }
    if (o->type == IO201) { o->ioskip += o->iopend; o->iopend = 0; }
    LeaveCriticalSection(&p->cs);
    while (n--) ob_release(o);
}
static int ob_idle(OB201 *o, int group)
{
    if (o->pending || (o->type == IO201 && o->iopend)) return 0;
    return group ? !o->running : !o->assoc;
}
static void ob_wait(OB201 *o, int group)
{
    EnterCriticalSection(&o->pool->cs);
    while (!ob_idle(o, group)) cv_wait(group ? &o->gdone : &o->done, &o->pool->cs, INFINITE);
    LeaveCriticalSection(&o->pool->cs);
}
static void ob_told(OB201 *o)                            /* (the pool's section held) */
{
    if (ob_idle(o, 1)) cv_all(&o->gdone);
    if (ob_idle(o, 0)) cv_all(&o->done);
}
/* nothing new comes from it any more */
static void ob_shut(OB201 *o)
{
    if (o->type == TIMER201) {
        LOCK_TM();
        if (o->tpend) { l_del(&o->te); o->tpend = 0; }
        if (!--g_tm.objs) cv_all(&g_tm.news);
        LeaveCriticalSection(&g_tm.cs);
    } else if (o->type == WAIT201) {
        LOCK_WQ();
        if (o->bucket) { BU201 *b = o->bucket; l_del(&o->we); o->bucket = NULL; b->objs--; SetEvent(b->news); }
        LeaveCriticalSection(&g_wq.cs);
    } else if (o->type == IO201) {
        LOCK_IO();
        if (!o->down && !--g_io.objs) {
            typedef BOOL (WINAPI *P)(HANDLE, DWORD, ULONG_PTR, LPOVERLAPPED); P f = (P)rexl_proc("KERNEL32.DLL", "PostQueuedCompletionStatus");
            (f ? f : (P)rex_PostQueuedCompletionStatus)(g_io.port, 0, 0, NULL);
        }
        LeaveCriticalSection(&g_io.cs);
    }
}
static int ob_release(OB201 *o)
{
    if (rexl_add(&o->ref, -1)) return 0;
    if (o->group) {
        GR201 *g = o->group;
        EnterCriticalSection(&g->cs);
        if (o->member) { l_del(&o->ge); o->member = 0; }
        LeaveCriticalSection(&g->cs);
        gr_release(g);
    }
    if (o->dup) CloseHandle(o->dup);
    po_unlock(o->pool);
    if (o->dll) FreeLibrary(o->dll);
    free201(o->co);
    if (o->gone) SetEvent(o->gone);
    free201(o->own);
    o->magic = 0;
    free201(o);
    return 1;
}
static void ob_close(OB201 *o) { ob_shut(o); o->down = 1; ob_release(o); }

static OB201 *ob_new(int type, PVOID cb, PVOID ctx, const ENV201 *e, LONG *st)
{
    OB201 *o = (OB201 *)new201(sizeof *o);
    if (!o) { *st = ST_NOMEM; return NULL; }
    if (e && e->Version != 1 && e->Version != 3) { free201(o); *st = ST_INVALID; return NULL; }
    if ((*st = po_lock(&o->pool, e)) != 0) { free201(o); return NULL; }
    o->magic = MAGIC201; o->ref = 1; o->type = type; o->cb = cb; o->ctx = ctx; o->prio = 1;
    if (e) {
        o->group = (GR201 *)e->Group; o->cancel = e->GroupCancel; o->final = e->Final; o->act = e->ActCtx;
        o->longrun = (int)(e->Flags & 1);
        if (e->Version == 3) o->prio = (int)e->Priority;
        if (e->RaceDll) {                                /* that DLL stays loaded as long as the object is there */
            char f[MAX_PATH]; f[0] = 0;
            if (GetModuleFileNameA((HMODULE)e->RaceDll, f, MAX_PATH)) o->dll = (LoadLibraryA)(f);
        }
    }
    return o;
}
/* the last step of making one: a simple callback runs from here on */
static void ob_begin(OB201 *o)
{
    if (o->type == SIMPLE201) ob_submit(o, 0);
    if (o->group) {
        GR201 *g = o->group;
        rexl_add(&g->ref, 1);
        EnterCriticalSection(&g->cs); l_before(&g->members, &o->ge); o->member = 1; LeaveCriticalSection(&g->cs);
    }
    if (o->type == SIMPLE201) ob_release(o);
}

/* ---- running a callback --------------------------------------------------------------------------- */
typedef void (CALLBACK *CB_SIMPLE)(PVOID, PVOID);
typedef void (CALLBACK *CB_WORK)(PVOID, PVOID, PVOID);
typedef void (CALLBACK *CB_WAIT)(PVOID, PVOID, PVOID, ULONG);
typedef void (CALLBACK *CB_IO)(PVOID, PVOID, PVOID, ULONG, ULONG_PTR, PVOID);
typedef void (CALLBACK *CB_NTIO)(PVOID, PVOID, PVOID, PVOID, PVOID);

static void run201(OB201 *o)                             /* the pool's section held, left meanwhile */
{
    PO201 *p = o->pool; IN201 in; CO201 c; ULONG res = 0; ULONG_PTR cookie = 0; int act = 0;
    typedef BOOL (WINAPI *PA)(HANDLE, ULONG_PTR *); typedef BOOL (WINAPI *PD)(DWORD, ULONG_PTR);
    memset(&in, 0, sizeof in); memset(&c, 0, sizeof c);
    o->pending--;
    if (o->type == WAIT201) { res = o->sig ? WAIT_OBJECT_0 : WAIT_TIMEOUT; if (o->sig) o->sig--; }
    else if (o->type == IO201 && o->nco) { int i; c = o->co[0]; o->nco--; for (i = 0; i < o->nco; i++) o->co[i] = o->co[i + 1]; }
    o->assoc++; o->running++;
    LeaveCriticalSection(&p->cs);
    in.o = o; in.tid = GetCurrentThreadId(); in.assoc = 1; in.longrun = o->longrun;
    if (o->act) { PA f = (PA)rexl_proc("KERNEL32.DLL", "ActivateActCtx"); act = f && f((HANDLE)o->act, &cookie); }     /* Windows XP and later */
    switch (o->type) {
    case SIMPLE201: ((CB_SIMPLE)o->cb)(&in, o->ctx); break;
    case WORK201: case TIMER201: ((CB_WORK)o->cb)(&in, o->ctx, o); break;
    case WAIT201: ((CB_WAIT)o->cb)(&in, o->ctx, o, res); break;
    default:
        if (o->nt) {
            ULONG_PTR iosb[2]; iosb[0] = c.ov ? c.ov->Internal : c.err; iosb[1] = c.bytes;
            ((CB_NTIO)o->cb)(&in, o->ctx, c.ov, iosb, o);
        } else ((CB_IO)o->cb)(&in, o->ctx, c.ov, c.err, c.bytes, o);
    }
    if (o->final) ((CB_SIMPLE)o->final)(&in, o->ctx);
    if (act) { PD f = (PD)rexl_proc("KERNEL32.DLL", "DeactivateActCtx"); if (f) f(0, cookie); }
    if (in.cs) LeaveCriticalSection(in.cs);
    if ((!in.mutex || ReleaseMutex(in.mutex)) && (!in.sem || ReleaseSemaphore(in.sem, in.semn, NULL)) && (!in.ev || SetEvent(in.ev)))
        if (in.lib) FreeLibrary(in.lib);
    EnterCriticalSection(&p->cs);
    if (o->type == SIMPLE201) o->down = 1;
    o->running--;
    if (in.assoc) o->assoc--;
    ob_told(o);
}
static L201 *next201(PO201 *p)
{
    int i; for (i = 0; i < 3; i++) if (p->q[i].n != &p->q[i]) return p->q[i].n;
    return NULL;
}
static DWORD WINAPI worker201(LPVOID arg)
{
    PO201 *p = (PO201 *)arg; L201 *e;
    EnterCriticalSection(&p->cs);
    for (;;) {
        while ((e = next201(p)) != NULL) {
            OB201 *o = OF201(e, pe);
            l_del(e);
            if (o->pending > 1) ob_queue(o);             /* the others get their turn between its callbacks */
            run201(o);
            p->busy--;
            LeaveCriticalSection(&p->cs);
            ob_release(o);                               /* (may end the pool's last object) */
            EnterCriticalSection(&p->cs);
        }
        if (p->down) break;
        if (!cv_wait(&p->news, &p->cs, IDLE201) && !next201(p) && !p->keep && (p->threads > (p->min > 1 ? p->min : 1) || (!p->min && !p->objs))) break;
    }
    p->threads--;
    LeaveCriticalSection(&p->cs);
    po_release(p);
    return 0;
}

/* ---- due times ---------------------------------------------------------------------------------------- */
/* a time-out as programs give it (100 ns; negative = from now, else a point in system time) on the tick counter's scale */
static ULONGLONG due201(LONGLONG v)
{
    ULONGLONG now = rex_GetTickCount64();
    if (v < 0) return now + ((ULONGLONG)-v + 9999) / 10000;
    {
        SYSTEMTIME st; FILETIME ft; LONGLONG t;
        GetSystemTime(&st); SystemTimeToFileTime(&st, &ft);        /* (NT 3.1 has no GetSystemTimeAsFileTime) */
        t = (LONGLONG)(((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime);
        return v <= t ? now : now + (ULONGLONG)(v - t + 9999) / 10000;
    }
}
static DWORD left201(ULONGLONG due, ULONGLONG now)
{
    if (due == NEVER201) return INFINITE;
    if (due <= now) return 0;
    return due - now > 0x7FFFFFF0UL ? 0x7FFFFFF0UL : (DWORD)(due - now);
}

/* ---- timers ------------------------------------------------------------------------------------------------ */
static void tm_insert(OB201 *o)                          /* in order of the due times */
{
    L201 *e;
    for (e = g_tm.list.n; e != &g_tm.list && OF201(e, te)->due <= o->due; e = e->n) ;
    l_before(e, &o->te); o->tpend = 1;
}
static DWORD WINAPI timers201(LPVOID arg)
{
    (void)arg;
    LOCK_TM();
    for (;;) {
        ULONGLONG now = rex_GetTickCount64(), lo = NEVER201, up = NEVER201; L201 *e;
        while ((e = g_tm.list.n) != &g_tm.list) {
            OB201 *o = OF201(e, te);
            if (o->due > now) break;
            l_del(e); o->tpend = 0;
            ob_submit(o, 0);
            if (o->period && !o->down) {
                o->due += o->period;
                if (o->due <= now) o->due = now + 1;
                tm_insert(o);
            }
        }
        for (e = g_tm.list.n; e != &g_tm.list; e = e->n) {         /* the window: several timers with one wake-up */
            OB201 *o = OF201(e, te);
            if (o->due >= up) break;
            lo = o->due;
            if (lo + o->window < up) up = lo + o->window;
        }
        if (g_tm.objs) { cv_wait(&g_tm.news, &g_tm.cs, left201(lo, now)); continue; }
        if (!cv_wait(&g_tm.news, &g_tm.cs, IDLE201) && !g_tm.objs) break;
    }
    g_tm.thread = 0;
    LeaveCriticalSection(&g_tm.cs);
    return 0;
}
static OB201 *tm_new(PVOID cb, PVOID ctx, const ENV201 *e, LONG *st)
{
    OB201 *o = ob_new(TIMER201, cb, ctx, e, st);
    if (!o) return NULL;
    LOCK_TM();
    if (!g_tm.thread) g_tm.thread = start201(timers201, NULL, 0);
    if (g_tm.thread) g_tm.objs++; else *st = ST_NOMEM;
    LeaveCriticalSection(&g_tm.cs);
    if (*st) { o->group = NULL; o->ref = 1; ob_release(o); return NULL; }
    ob_begin(o);
    return o;
}
static int tm_set(OB201 *o, const LONGLONG *t, DWORD period, DWORD window)       /* was it set and is it called off now? */
{
    int now = 0, was, on = t != NULL;
    LOCK_TM();
    was = o->tpend;
    o->tset = on;
    if (o->tpend) { l_del(&o->te); o->tpend = 0; }
    if (on) {
        if (*t == 0) { now = 1; o->due = rex_GetTickCount64() + period; if (!period) on = 0; }      /* at once, then every period */
        else o->due = due201(*t);
    }
    if (on) {
        o->period = period; o->window = window;
        tm_insert(o);
        if (g_tm.list.n == &o->te) cv_all(&g_tm.news);
    }
    LeaveCriticalSection(&g_tm.cs);
    if (now) ob_submit(o, 0);
    return was;
}

/* ---- waits --------------------------------------------------------------------------------------------------- */
static DWORD WINAPI waits201(LPVOID arg)
{
    BU201 *b = (BU201 *)arg; OB201 *ob[WAITS201]; LONG ser[WAITS201]; HANDLE hs[WAITS201 + 1]; int n; DWORD r; L201 *e, *nx;
    LOCK_WQ();
    for (;;) {
        ULONGLONG now = rex_GetTickCount64(), due = NEVER201;
        n = 0;
        for (e = b->waiting.n; e != &b->waiting; e = nx) {
            OB201 *o = OF201(e, we);
            nx = e->n;
            if (o->wdue <= now) {                        /* one callback for each time it is set */
                l_del(e); l_before(&b->reserved, e); o->wpend = 0;
                ob_submit(o, 0);
            } else {
                if (o->wdue < due) due = o->wdue;
                rexl_add(&o->ref, 1);
                ob[n] = o; ser[n] = o->serial; hs[n] = o->dup ? o->dup : o->h; n++;
            }
        }
        hs[n] = b->news;
        LeaveCriticalSection(&g_wq.cs);
        r = WaitForMultipleObjects((DWORD)n + 1, hs, FALSE, b->objs ? left201(due, now) : IDLE201);
        if (r == WAIT_FAILED && n) {                     /* one of the handles is none (any more): it alone is passed over */
            int i;
            for (i = 0; i < n; i++) if (WaitForSingleObject(hs[i], 0) == WAIT_FAILED) {
                EnterCriticalSection(&g_wq.cs);
                if (ob[i]->bucket == b && ob[i]->serial == ser[i] && ob[i]->wpend) { l_del(&ob[i]->we); l_before(&b->reserved, &ob[i]->we); ob[i]->wpend = 0; }
                LeaveCriticalSection(&g_wq.cs);
                rexsh_trace("SetThreadpoolWait: not a handle that can be waited for", "", (DWORD)(ULONG_PTR)hs[i], 0);
            }
        }
        LOCK_WQ();
        if (r >= WAIT_ABANDONED_0 && r < WAIT_ABANDONED_0 + (DWORD)n) r -= WAIT_ABANDONED_0;
        if (r < (DWORD)n) {
            OB201 *o = ob[r];
            if (o->bucket == b && o->serial == ser[r] && o->wpend) {
                l_del(&o->we); l_before(&b->reserved, &o->we); o->wpend = 0;
                ob_submit(o, 1);
            }
        }
        while (n) {
            OB201 *o = ob[--n];
            LeaveCriticalSection(&g_wq.cs); ob_release(o); LOCK_WQ();
        }
        if (!b->objs && r == WAIT_TIMEOUT) break;
    }
    l_del(&b->be); g_wq.n--;
    LeaveCriticalSection(&g_wq.cs);
    CloseHandle(b->news);
    free201(b);
    return 0;
}
static OB201 *wt_new(PVOID cb, PVOID ctx, const ENV201 *e, LONG *st)
{
    OB201 *o = ob_new(WAIT201, cb, ctx, e, st); L201 *l; BU201 *b = NULL;
    if (!o) return NULL;
    LOCK_WQ();
    for (l = g_wq.list.n; l != &g_wq.list; l = l->n) if (((BU201 *)l)->objs < WAITS201) { b = (BU201 *)l; break; }
    if (!b && (b = (BU201 *)new201(sizeof *b)) != NULL) {
        l_init(&b->reserved); l_init(&b->waiting);
        b->news = CreateEventA(NULL, FALSE, FALSE, NULL);
        if (b->news && start201(waits201, b, 0)) { l_before(&g_wq.list, &b->be); g_wq.n++; }
        else { if (b->news) CloseHandle(b->news); free201(b); b = NULL; }
    }
    if (b) { l_before(&b->reserved, &o->we); o->bucket = b; b->objs++; } else *st = ST_NOMEM;
    LeaveCriticalSection(&g_wq.cs);
    if (*st) { o->group = NULL; ob_release(o); return NULL; }
    ob_begin(o);
    return o;
}
static int wt_set(OB201 *o, HANDLE h, const LONGLONG *t)
{
    int was; BU201 *b; HANDLE old;
    LOCK_WQ();
    was = o->wpend; b = o->bucket; old = o->dup; o->dup = NULL;
    /* a copy: programs close a timer's handle right after this call */
    if (h && !DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &o->dup, 0, FALSE, DUPLICATE_SAME_ACCESS)) o->dup = NULL;
    o->serial++; o->h = h;
    if (b && (h || o->wpend)) {
        l_del(&o->we);
        o->wdue = h && t ? (*t == 0 ? rex_GetTickCount64() : due201(*t)) : NEVER201;
        l_before(h ? &b->waiting : &b->reserved, &o->we);
        o->wpend = h != NULL;
        SetEvent(b->news);
    }
    LeaveCriticalSection(&g_wq.cs);
    if (old) CloseHandle(old);
    return was;
}

/* ---- I/O -------------------------------------------------------------------------------------------------------- */
static DWORD WINAPI iothread201(LPVOID arg)
{
    typedef BOOL (WINAPI *P)(HANDLE, LPDWORD, PULONG_PTR, LPOVERLAPPED *, DWORD); P get = (P)rexl_proc("KERNEL32.DLL", "GetQueuedCompletionStatus");
    (void)arg;
    if (!get) get = (P)rex_GetQueuedCompletionStatus;
    LOCK_IO();
    for (;;) {
        DWORD n = 0, err = 0; ULONG_PTR key = 0; LPOVERLAPPED ov = NULL; OB201 *o; int destroy = 0, skip = 0;
        LeaveCriticalSection(&g_io.cs);
        if (!get(g_io.port, &n, &key, &ov, INFINITE)) { err = GetLastError(); if (!ov) { key = 0; Sleep(10); } }
        LOCK_IO();
        o = (OB201 *)key;
        if (o && o->magic != MAGIC201) { bound201((struct BI201 *)key, err, n, ov); o = NULL; }        /* BindIoCompletionCallback */
        if (o && (o->down || o->ioclose)) {
            EnterCriticalSection(&o->pool->cs);
            if (!o->iopend) { if (o->ioskip) --o->ioskip; if (o->ioskip) skip = 1; else destroy = 1; }
            LeaveCriticalSection(&o->pool->cs);
            if (skip) continue;
        }
        if (destroy) { --g_io.objs; o->down = 1; ob_release(o); }
        else if (o) {
            int ok = 0;
            EnterCriticalSection(&o->pool->cs);
            if (o->iopend) {
                --o->iopend;
                if (o->nco == o->mco) {
                    CO201 *c = (CO201 *)new201((SIZE_T)(o->mco + 8) * sizeof *c);
                    if (c) { if (o->co) memcpy(c, o->co, (SIZE_T)o->nco * sizeof *c); free201(o->co); o->co = c; o->mco += 8; }
                }
                if (o->nco < o->mco) { CO201 *c = &o->co[o->nco++]; c->ov = ov; c->err = err; c->bytes = n; ok = 1; }
            }
            LeaveCriticalSection(&o->pool->cs);
            if (ok) ob_submit(o, 0);
        }
        if (!g_io.objs && !cv_wait(&g_io.news, &g_io.cs, IDLE201) && !g_io.objs) break;
    }
    g_io.thread = 0;
    LeaveCriticalSection(&g_io.cs);
    return 0;
}
static HANDLE io_port(HANDLE file, HANDLE to, ULONG_PTR key)        /* the system's completion ports, or REXSHIM's (Windows NT 3.1, 9x) */
{
    typedef HANDLE (WINAPI *P)(HANDLE, HANDLE, ULONG_PTR, DWORD); P f = (P)rexl_proc("KERNEL32.DLL", "CreateIoCompletionPort");
    return (f ? f : (P)rex_CreateIoCompletionPort)(file, to, key, 0);
}
static int io_ready(void)                                /* (its section held) */
{
    if (!g_io.port) g_io.port = io_port(INVALID_HANDLE_VALUE, NULL, 0);
    if (g_io.port && !g_io.thread) g_io.thread = start201(iothread201, NULL, 0);
    return g_io.port && g_io.thread;
}
static OB201 *io_new(HANDLE file, PVOID cb, PVOID ctx, const ENV201 *e, LONG *st, DWORD *err)
{
    OB201 *o = ob_new(IO201, cb, ctx, e, st);
    *err = 0;
    if (!o) return NULL;
    LOCK_IO();
    if (!io_ready()) *st = ST_NOMEM;
    else if (!io_port(file, g_io.port, (ULONG_PTR)o)) { *err = GetLastError(); *st = ST_FAILED; }
    else if (!g_io.objs++) cv_one(&g_io.news);
    LeaveCriticalSection(&g_io.cs);
    if (*st) { o->group = NULL; ob_release(o); return NULL; }
    ob_begin(o);
    return o;
}

/* ---- kernel32 ------------------------------------------------------------------------------------------------------ */
static DWORD w32_201(LONG st)
{
    return st == 0 ? 0 : st == ST_NOMEM ? ERROR_NOT_ENOUGH_MEMORY : st == ST_INVALID ? ERROR_INVALID_PARAMETER : st == ST_THREADS ? ERROR_TOO_MANY_TCBS : ERROR_GEN_FAILURE;
}
#define GIVE201(o, st) do { if (!(o)) SetLastError(w32_201(st)); return (o); } while (0)

REXAPI PVOID WINAPI rex_CreateThreadpool(PVOID reserved)
{
    PO201 *p = NULL; LONG st = reserved ? ST_INVALID : po_new(&p);
    GIVE201(p, st);
}
REXAPI void WINAPI rex_CloseThreadpool(PVOID pool)
{
    PO201 *p = (PO201 *)pool;
    EnterCriticalSection(&p->cs); p->down = 1; cv_all(&p->news); LeaveCriticalSection(&p->cs);
    po_release(p);
}
REXAPI void WINAPI rex_SetThreadpoolThreadMaximum(PVOID pool, DWORD n)
{
    PO201 *p = (PO201 *)pool;
    EnterCriticalSection(&p->cs);
    p->max = n > 0x7FFFFFFFUL ? 0x7FFFFFFF : n ? (int)n : 1; if (p->min > p->max) p->min = p->max;
    LeaveCriticalSection(&p->cs);
}
REXAPI BOOL WINAPI rex_SetThreadpoolThreadMinimum(PVOID pool, DWORD n)
{
    PO201 *p = (PO201 *)pool; int ok = 1;
    EnterCriticalSection(&p->cs);
    while (p->threads < (int)n && (ok = po_thread(p)) != 0) ;
    if (ok) { p->min = (int)n; if (p->max < p->min) p->max = p->min; }
    LeaveCriticalSection(&p->cs);
    if (!ok) SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    return ok;
}
REXAPI BOOL WINAPI rex_SetThreadpoolStackInformation(PVOID pool, PVOID si)
{
    PO201 *p = (PO201 *)pool; SIZE_T *s = (SIZE_T *)si;             /* { reserve, commit } */
    if (!s) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    EnterCriticalSection(&p->cs); p->reserve = s[0]; p->commit = s[1]; LeaveCriticalSection(&p->cs);
    return TRUE;
}
REXAPI BOOL WINAPI rex_QueryThreadpoolStackInformation(PVOID pool, PVOID si)
{
    PO201 *p = (PO201 *)pool; SIZE_T *s = (SIZE_T *)si, r, c;
    if (!s) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    EnterCriticalSection(&p->cs); r = p->reserve; c = p->commit; LeaveCriticalSection(&p->cs);
    if (!r) {                                            /* none set: what the program's file says */
        BYTE *b = (BYTE *)GetModuleHandleA(NULL); IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + *(LONG *)(b + 0x3C));
        r = nt->OptionalHeader.SizeOfStackReserve; if (!c) c = nt->OptionalHeader.SizeOfStackCommit;
    }
    s[0] = r; s[1] = c;
    return TRUE;
}
REXAPI PVOID WINAPI rex_CreateThreadpoolCleanupGroup(void)
{
    GR201 *g = (GR201 *)new201(sizeof *g);
    if (!g) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return NULL; }
    g->ref = 1; InitializeCriticalSection(&g->cs); l_init(&g->members);
    return g;
}
REXAPI void WINAPI rex_CloseThreadpoolCleanupGroup(PVOID group) { GR201 *g = (GR201 *)group; g->down = 1; gr_release(g); }
REXAPI void WINAPI rex_CloseThreadpoolCleanupGroupMembers(PVOID group, BOOL cancel, PVOID ctx)
{
    GR201 *g = (GR201 *)group; L201 mine, *e, *nx;
    l_init(&mine);
    EnterCriticalSection(&g->cs);
    for (e = g->members.n; e != &g->members; e = nx) {
        OB201 *o = OF201(e, ge);
        nx = e->n;
        l_del(e); o->member = 0;
        if (rexl_add(&o->ref, 1) == 1) { rexl_add(&o->ref, -1); continue; }      /* it is going already */
        ob_shut(o);
        l_before(&mine, e);
    }
    LeaveCriticalSection(&g->cs);
    if (cancel) for (e = mine.n; e != &mine; e = e->n) ob_cancel(OF201(e, ge));
    for (e = mine.n; e != &mine; e = nx) {
        OB201 *o = OF201(e, ge);
        nx = e->n;
        ob_wait(o, 1);
        if (!o->down) {
            if (cancel && o->cancel) ((CB_SIMPLE)o->cancel)(o->ctx, ctx);
            if (o->type != SIMPLE201) ob_release(o);
        }
        o->down = 1;
        ob_release(o);
    }
}

REXAPI PVOID WINAPI rex_CreateThreadpoolWork(PVOID cb, PVOID ctx, PVOID env)
{
    LONG st = 0; OB201 *o = ob_new(WORK201, cb, ctx, (ENV201 *)env, &st);
    if (o) ob_begin(o);
    GIVE201(o, st);
}
REXAPI void WINAPI rex_SubmitThreadpoolWork(PVOID w) { ob_submit((OB201 *)w, 0); }
REXAPI BOOL WINAPI rex_TrySubmitThreadpoolCallback(PVOID cb, PVOID ctx, PVOID env)
{
    LONG st = 0; OB201 *o = ob_new(SIMPLE201, cb, ctx, (ENV201 *)env, &st);
    if (!o) { SetLastError(w32_201(st)); return FALSE; }
    ob_begin(o);
    return TRUE;
}
static void waitfor201(PVOID x, BOOL cancel) { OB201 *o = (OB201 *)x; if (cancel) ob_cancel(o); ob_wait(o, 0); }
REXAPI void WINAPI rex_WaitForThreadpoolWorkCallbacks(PVOID w, BOOL cancel) { waitfor201(w, cancel); }
REXAPI void WINAPI rex_CloseThreadpoolWork(PVOID w) { ob_close((OB201 *)w); }

REXAPI PVOID WINAPI rex_CreateThreadpoolTimer(PVOID cb, PVOID ctx, PVOID env) { LONG st = 0; OB201 *o = tm_new(cb, ctx, (ENV201 *)env, &st); GIVE201(o, st); }
static const LONGLONG *ft201(const FILETIME *f, LONGLONG *v) { if (!f) return NULL; *v = (LONGLONG)(((ULONGLONG)f->dwHighDateTime << 32) | f->dwLowDateTime); return v; }
REXAPI BOOL WINAPI rex_SetThreadpoolTimerEx(PVOID t, FILETIME *due, DWORD period, DWORD window) { LONGLONG v; return tm_set((OB201 *)t, ft201(due, &v), period, window); }
REXAPI void WINAPI rex_SetThreadpoolTimer(PVOID t, FILETIME *due, DWORD period, DWORD window) { LONGLONG v; tm_set((OB201 *)t, ft201(due, &v), period, window); }
REXAPI BOOL WINAPI rex_IsThreadpoolTimerSet(PVOID t) { return ((OB201 *)t)->tset; }
REXAPI void WINAPI rex_WaitForThreadpoolTimerCallbacks(PVOID t, BOOL cancel) { waitfor201(t, cancel); }
REXAPI void WINAPI rex_CloseThreadpoolTimer(PVOID t) { ob_close((OB201 *)t); }

REXAPI PVOID WINAPI rex_CreateThreadpoolWait(PVOID cb, PVOID ctx, PVOID env) { LONG st = 0; OB201 *o = wt_new(cb, ctx, (ENV201 *)env, &st); GIVE201(o, st); }
REXAPI BOOL WINAPI rex_SetThreadpoolWaitEx(PVOID w, HANDLE h, FILETIME *timeout, PVOID reserved) { LONGLONG v; (void)reserved; return wt_set((OB201 *)w, h, ft201(timeout, &v)); }
REXAPI void WINAPI rex_SetThreadpoolWait(PVOID w, HANDLE h, FILETIME *timeout) { LONGLONG v; wt_set((OB201 *)w, h, ft201(timeout, &v)); }
REXAPI void WINAPI rex_WaitForThreadpoolWaitCallbacks(PVOID w, BOOL cancel) { waitfor201(w, cancel); }
REXAPI void WINAPI rex_CloseThreadpoolWait(PVOID w) { ob_close((OB201 *)w); }

REXAPI PVOID WINAPI rex_CreateThreadpoolIo(HANDLE file, PVOID cb, PVOID ctx, PVOID env)
{
    LONG st = 0; DWORD err; OB201 *o = io_new(file, cb, ctx, (ENV201 *)env, &st, &err);
    if (!o) SetLastError(err ? err : w32_201(st));
    return o;
}
REXAPI void WINAPI rex_StartThreadpoolIo(PVOID io) { OB201 *o = (OB201 *)io; EnterCriticalSection(&o->pool->cs); o->iopend++; LeaveCriticalSection(&o->pool->cs); }
REXAPI void WINAPI rex_CancelThreadpoolIo(PVOID io)
{
    OB201 *o = (OB201 *)io;
    EnterCriticalSection(&o->pool->cs); if (o->iopend) o->iopend--; ob_told(o); LeaveCriticalSection(&o->pool->cs);
}
REXAPI void WINAPI rex_WaitForThreadpoolIoCallbacks(PVOID io, BOOL cancel) { waitfor201(io, cancel); }
REXAPI void WINAPI rex_CloseThreadpoolIo(PVOID io)
{
    OB201 *o = (OB201 *)io; int now;
    EnterCriticalSection(&o->pool->cs); o->ioclose = 1; now = !o->iopend && !o->ioskip; LeaveCriticalSection(&o->pool->cs);
    if (now) ob_close(o);                                /* else with the last packet */
}

/* a callback about itself */
REXAPI void WINAPI rex_SetEventWhenCallbackReturns(PVOID in, HANDLE h) { IN201 *i = (IN201 *)in; if (i && !i->ev) i->ev = h; }
REXAPI void WINAPI rex_ReleaseMutexWhenCallbackReturns(PVOID in, HANDLE h) { IN201 *i = (IN201 *)in; if (i && !i->mutex) i->mutex = h; }
REXAPI void WINAPI rex_ReleaseSemaphoreWhenCallbackReturns(PVOID in, HANDLE h, DWORD n) { IN201 *i = (IN201 *)in; if (i && !i->sem) { i->sem = h; i->semn = (LONG)n; } }
REXAPI void WINAPI rex_LeaveCriticalSectionWhenCallbackReturns(PVOID in, CRITICAL_SECTION *cs) { IN201 *i = (IN201 *)in; if (i && !i->cs) i->cs = cs; }
REXAPI void WINAPI rex_FreeLibraryWhenCallbackReturns(PVOID in, HMODULE m) { IN201 *i = (IN201 *)in; if (i && !i->lib) i->lib = m; }
static LONG longrun201(IN201 *i)
{
    PO201 *p; LONG st = 0;
    if (!i || i->tid != GetCurrentThreadId()) return ST_FAILED;
    if (i->longrun) return 0;
    p = i->o->pool;
    EnterCriticalSection(&p->cs);
    if (p->busy >= p->threads) { if (p->threads >= p->max) st = ST_THREADS; else if (!po_thread(p)) st = ST_NOMEM; }
    LeaveCriticalSection(&p->cs);
    i->longrun = 1;
    return st;
}
REXAPI BOOL WINAPI rex_CallbackMayRunLong(PVOID in) { LONG st = longrun201((IN201 *)in); if (st) SetLastError(w32_201(st)); return st == 0; }
REXAPI void WINAPI rex_DisassociateCurrentThreadFromCallback(PVOID in)
{
    IN201 *i = (IN201 *)in; PO201 *p;
    if (!i || i->tid != GetCurrentThreadId() || !i->assoc) return;
    p = i->o->pool;
    EnterCriticalSection(&p->cs); i->o->assoc--; ob_told(i->o); LeaveCriticalSection(&p->cs);
    i->assoc = 0;
}

/* ---- registered waits (Windows 2000) --------------------------------------------------------------------------------- */
/* Each wait had a thread of its own before.  The next wait of one that is not
 * for once only begins when its callback has returned, so an event that stays
 * set does not pile callbacks up. */
typedef struct { DWORD magic; OB201 *o; VOID (CALLBACK *cb)(PVOID, BOOLEAN); PVOID ctx; HANDLE h; DWORD ms; ULONG fl; int dead; DWORD tid; } RW201;
#define RWMAGIC 0x54494157UL                             /* "WAIT" */
static void rwset201(RW201 *w)
{
    LONGLONG t = -(LONGLONG)w->ms * 10000;
    if (w->ms == 0) t = -1;
    wt_set(w->o, w->h, w->ms == INFINITE ? NULL : &t);
}
static void CALLBACK rwcb201(PVOID in, PVOID ctx, PVOID wait, ULONG res)
{
    RW201 *w = (RW201 *)ctx; (void)in; (void)wait;
    if (w->dead) return;
    w->tid = GetCurrentThreadId();
    w->cb(w->ctx, (BOOLEAN)(res == WAIT_TIMEOUT));
    w->tid = 0;
    if (!(w->fl & 8) && !w->dead) rwset201(w);           /* WT_EXECUTEONLYONCE */
}
REXAPI BOOL WINAPI rex_RegisterWaitForSingleObject(PHANDLE out, HANDLE h, PVOID cb, PVOID ctx, ULONG ms, ULONG fl)
{
    RW201 *w; ENV201 e; LONG st = 0; HANDLE d;
    if (!out || !cb) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    if (!DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS)) return FALSE;      /* no handle at all */
    CloseHandle(d);
    w = (RW201 *)new201(sizeof *w);
    if (!w) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    memset(&e, 0, sizeof e); e.Version = 1; e.Flags = ((fl & 0x10) ? 1 : 0) | ((fl & 0x81) ? 2 : 0);       /* long function; I/O or persistent thread */
    w->magic = RWMAGIC; *(PVOID *)&w->cb = cb; w->ctx = ctx; w->h = h; w->ms = ms; w->fl = fl;
    w->o = wt_new((PVOID)rwcb201, w, &e, &st);
    if (!w->o) { free201(w); SetLastError(w32_201(st)); return FALSE; }
    w->o->own = w;
    *out = (HANDLE)w;
    rwset201(w);
    return TRUE;
}
REXAPI BOOL WINAPI rex_UnregisterWaitEx(HANDLE hw, HANDLE ev)
{
    RW201 *w = (RW201 *)hw; OB201 *o; int busy, mine;
    if (!w || IsBadReadPtr(w, sizeof *w) || w->magic != RWMAGIC) { SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    w->magic = 0; w->dead = 1; o = w->o; mine = w->tid == GetCurrentThreadId();
    wt_set(o, NULL, NULL);
    ob_cancel(o);
    if (ev == INVALID_HANDLE_VALUE && !mine) ob_wait(o, 0);       /* (its own callback cannot wait for itself) */
    EnterCriticalSection(&o->pool->cs); busy = o->running > 0; if (ev && ev != INVALID_HANDLE_VALUE) o->gone = ev; LeaveCriticalSection(&o->pool->cs);
    ob_close(o);                                         /* with the last callback, and w with it */
    if (busy && !mine) { SetLastError(ERROR_IO_PENDING); return FALSE; }                  /* (from its own callback: done - Wine's thread test) */
    return TRUE;
}
REXAPI BOOL WINAPI rex_UnregisterWait(HANDLE hw) { return rex_UnregisterWaitEx(hw, NULL); }

/* BindIoCompletionCallback: every operation on the file ends in a callback
 * (error, bytes, OVERLAPPED), without Start... and Cancel... */
typedef struct BI201 { DWORD magic; VOID (CALLBACK *fn)(DWORD, DWORD, LPOVERLAPPED); } BI201;
typedef struct { VOID (CALLBACK *fn)(DWORD, DWORD, LPOVERLAPPED); DWORD err, n; LPOVERLAPPED ov; } BR201;
#define BIMAGIC 0x444E4942UL                             /* "BIND" */
static void CALLBACK bicb201(PVOID in, PVOID ctx) { BR201 r = *(BR201 *)ctx; (void)in; free201(ctx); r.fn(r.err, r.n, r.ov); }
static void bound201(struct BI201 *b, DWORD err, DWORD n, LPOVERLAPPED ov)
{
    BR201 *r = (BR201 *)new201(sizeof *r);
    if (!r) return;
    r->fn = b->fn; r->err = err; r->n = n; r->ov = ov;
    if (!rex_TrySubmitThreadpoolCallback((PVOID)bicb201, r, NULL)) free201(r);
}
REXAPI BOOL WINAPI rex_BindIoCompletionCallback(HANDLE file, PVOID fn, ULONG fl)
{
    BI201 *b; HANDLE port = NULL; DWORD e = 0;
    if (!fn || fl) { SetLastError(ERROR_INVALID_PARAMETER); return FALSE; }
    b = (BI201 *)new201(sizeof *b);
    if (!b) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return FALSE; }
    b->magic = BIMAGIC; *(PVOID *)&b->fn = fn;
    LOCK_IO();
    if (!io_ready()) e = ERROR_NOT_ENOUGH_MEMORY;
    else if ((port = io_port(file, g_io.port, (ULONG_PTR)b)) == NULL) e = GetLastError();
    else if (!g_io.objs++) cv_one(&g_io.news);           /* (the file keeps it: the thread stays) */
    LeaveCriticalSection(&g_io.cs);
    if (!port) { free201(b); SetLastError(e); return FALSE; }
    return TRUE;
}

/* ---- ntdll: the same with NTSTATUS answers --------------------------------------------------------------------------- */
#define ALLOC201(call) do { LONG st = 0; OB201 *o = call; if (o) *out = o; return st; } while (0)
REXAPI LONG WINAPI rex_TpAllocPool(PVOID *out, PVOID reserved) { return reserved ? ST_INVALID : po_new((PO201 **)out); }
REXAPI void WINAPI rex_TpReleasePool(PVOID p) { rex_CloseThreadpool(p); }
REXAPI void WINAPI rex_TpSetPoolMaxThreads(PVOID p, DWORD n) { rex_SetThreadpoolThreadMaximum(p, n); }
REXAPI LONG WINAPI rex_TpSetPoolMinThreads(PVOID p, DWORD n) { return rex_SetThreadpoolThreadMinimum(p, n) ? 0 : ST_NOMEM; }
REXAPI LONG WINAPI rex_TpSetPoolStackInformation(PVOID p, PVOID s) { return rex_SetThreadpoolStackInformation(p, s) ? 0 : ST_INVALID; }
REXAPI LONG WINAPI rex_TpQueryPoolStackInformation(PVOID p, PVOID s) { return rex_QueryThreadpoolStackInformation(p, s) ? 0 : ST_INVALID; }
REXAPI LONG WINAPI rex_TpAllocCleanupGroup(PVOID *out) { PVOID g = rex_CreateThreadpoolCleanupGroup(); if (!g) return ST_NOMEM; *out = g; return 0; }
REXAPI void WINAPI rex_TpReleaseCleanupGroup(PVOID g) { rex_CloseThreadpoolCleanupGroup(g); }
REXAPI void WINAPI rex_TpReleaseCleanupGroupMembers(PVOID g, BOOL cancel, PVOID ctx) { rex_CloseThreadpoolCleanupGroupMembers(g, cancel, ctx); }
REXAPI LONG WINAPI rex_TpAllocWork(PVOID *out, PVOID cb, PVOID ctx, PVOID env) { LONG st = 0; OB201 *o = ob_new(WORK201, cb, ctx, (ENV201 *)env, &st); if (o) { *out = o; ob_begin(o); } return st; }
REXAPI void WINAPI rex_TpPostWork(PVOID w) { ob_submit((OB201 *)w, 0); }
REXAPI void WINAPI rex_TpWaitForWork(PVOID w, BOOL cancel) { waitfor201(w, cancel); }
REXAPI void WINAPI rex_TpReleaseWork(PVOID w) { ob_close((OB201 *)w); }
REXAPI LONG WINAPI rex_TpSimpleTryPost(PVOID cb, PVOID ctx, PVOID env) { LONG st = 0; OB201 *o = ob_new(SIMPLE201, cb, ctx, (ENV201 *)env, &st); if (o) ob_begin(o); return st; }
REXAPI LONG WINAPI rex_TpAllocTimer(PVOID *out, PVOID cb, PVOID ctx, PVOID env) { ALLOC201(tm_new(cb, ctx, (ENV201 *)env, &st)); }
REXAPI void WINAPI rex_TpSetTimer(PVOID t, LARGE_INTEGER *due, LONG period, LONG window) { tm_set((OB201 *)t, due ? &due->QuadPart : NULL, (DWORD)period, (DWORD)window); }
REXAPI BOOL WINAPI rex_TpIsTimerSet(PVOID t) { return ((OB201 *)t)->tset; }
REXAPI void WINAPI rex_TpWaitForTimer(PVOID t, BOOL cancel) { waitfor201(t, cancel); }
REXAPI void WINAPI rex_TpReleaseTimer(PVOID t) { ob_close((OB201 *)t); }
REXAPI LONG WINAPI rex_TpAllocWait(PVOID *out, PVOID cb, PVOID ctx, PVOID env) { ALLOC201(wt_new(cb, ctx, (ENV201 *)env, &st)); }
REXAPI void WINAPI rex_TpSetWait(PVOID w, HANDLE h, LARGE_INTEGER *t) { wt_set((OB201 *)w, h, t ? &t->QuadPart : NULL); }
REXAPI void WINAPI rex_TpWaitForWait(PVOID w, BOOL cancel) { waitfor201(w, cancel); }
REXAPI void WINAPI rex_TpReleaseWait(PVOID w) { ob_close((OB201 *)w); }
REXAPI LONG WINAPI rex_TpAllocIoCompletion(PVOID *out, HANDLE file, PVOID cb, PVOID ctx, PVOID env)
{
    LONG st = 0; DWORD err; OB201 *o = io_new(file, cb, ctx, (ENV201 *)env, &st, &err);
    if (!o) return err == ERROR_INVALID_HANDLE ? (LONG)0xC0000008L : st == ST_FAILED ? ST_INVALID : st;
    o->nt = 1; *out = o;
    return 0;
}
REXAPI void WINAPI rex_TpStartAsyncIoOperation(PVOID io) { rex_StartThreadpoolIo(io); }
REXAPI void WINAPI rex_TpCancelAsyncIoOperation(PVOID io) { rex_CancelThreadpoolIo(io); }
REXAPI void WINAPI rex_TpWaitForIoCompletion(PVOID io, BOOL cancel) { waitfor201(io, cancel); }
REXAPI void WINAPI rex_TpReleaseIoCompletion(PVOID io) { rex_CloseThreadpoolIo(io); }
REXAPI void WINAPI rex_TpCallbackSetEventOnCompletion(PVOID in, HANDLE h) { rex_SetEventWhenCallbackReturns(in, h); }
REXAPI void WINAPI rex_TpCallbackReleaseMutexOnCompletion(PVOID in, HANDLE h) { rex_ReleaseMutexWhenCallbackReturns(in, h); }
REXAPI void WINAPI rex_TpCallbackReleaseSemaphoreOnCompletion(PVOID in, HANDLE h, DWORD n) { rex_ReleaseSemaphoreWhenCallbackReturns(in, h, n); }
REXAPI void WINAPI rex_TpCallbackLeaveCriticalSectionOnCompletion(PVOID in, CRITICAL_SECTION *cs) { rex_LeaveCriticalSectionWhenCallbackReturns(in, cs); }
REXAPI void WINAPI rex_TpCallbackUnloadDllOnCompletion(PVOID in, HMODULE m) { rex_FreeLibraryWhenCallbackReturns(in, m); }
REXAPI LONG WINAPI rex_TpCallbackMayRunLong(PVOID in) { return longrun201((IN201 *)in); }
REXAPI void WINAPI rex_TpDisassociateCallback(PVOID in) { rex_DisassociateCurrentThreadFromCallback(in); }
