/* RetroExtender - REX64: thread pools (Windows Vista) as 64-bit code: work, timers, waits, completion of files, groups.  Part of kernel32.c.
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 */
enum { T_SIMPLE, T_WORK, T_TIMER, T_WAIT, T_IO, T_BIND };
typedef struct TPOOL { struct TPOOL *next; LONG refs; u32 max, min, threads, idle; struct TOBJ *head, *tail; CONDITION_VARIABLE cv; } TPOOL;
typedef struct TGRP { struct TOBJ *list; } TGRP;
typedef struct TOBJ {
    u32 kind; TPOOL *p; TGRP *g; struct TOBJ *gn, **gp, *qn, *tn; void *cb, *ctx, *fin, *gcancel; HMODULE race; u32 pending, running, closed; CONDITION_VARIABLE done;
    int armed; u64 due; u32 period;                             /* timers; due also for waits (~0: for ever) */
    HANDLE h; u32 gen, result; struct WTHR *wt;                 /* waits, files */
} TOBJ;
typedef struct TINST { TOBJ *o; HANDLE ev, sem, mtx; DWORD n; CRITICAL_SECTION *cs; HMODULE mod; int left; } TINST;
#define WMAX 60
typedef struct WTHR { struct WTHR *next; HANDLE wake; TOBJ *o[WMAX]; u32 n; } WTHR;
static CRITICAL_SECTION tp; static TPOOL tp_def = { 0, 1, 64, 0 }, *tp_all; static TOBJ *tp_timers; static CONDITION_VARIABLE tp_tick; static int tp_helper; static WTHR *tp_waits; static HANDLE tp_port; static u32 tp_iothr, tp_ioidle, tp_cpus;
static void *tp_new(u32 n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static u64 tp_now(void) { return GetTickCount64() * 10000; }
static BOOL tp_thread(LPTHREAD_START_ROUTINE f, void *p) { DWORD id; HANDLE t = CreateThread(0, 0x40000, f, p, STACK_SIZE_PARAM_IS_A_RESERVATION, &id); if (!t) return 0; CloseHandle(t); return 1; }
static void tp_unq(TOBJ *o) { TPOOL *p = o->p; TOBJ **q, *l = 0; for (q = &p->head; *q; l = *q, q = &(*q)->qn) if (*q == o) { *q = o->qn; if (p->tail == o) p->tail = l; o->qn = 0; return; } }
static void tp_pdrop(TPOOL *p) { TPOOL **q; if (--p->refs) return; for (q = &tp_all; *q; q = &(*q)->next) if (*q == p) { *q = p->next; break; } if (!p->threads) HeapFree(GetProcessHeap(), 0, p); else p->max = 0, WakeAllConditionVariable(&p->cv); }
static void tp_gone(TOBJ *o)                                    /* closed and nothing left of it: tp is held */
{
    if (!o->closed || o->pending || o->running) return; if (o->g) { *o->gp = o->gn; if (o->gn) o->gn->gp = o->gp; } if (o->p) tp_pdrop(o->p); HeapFree(GetProcessHeap(), 0, o);
}
static void tp_call(TOBJ *o, u32 res, OVERLAPPED *ov, u32 err, u64 n)      /* one callback; o->running counts it already; tp is not held */
{
    TINST i; HMODULE race = o->race; RtlZeroMemory(&i, sizeof i); i.o = o;
    switch (o->kind) {
    case T_SIMPLE: ((void (WINAPI*)(void*, void*))o->cb)(&i, o->ctx); break;
    case T_WORK: case T_TIMER: ((void (WINAPI*)(void*, void*, void*))o->cb)(&i, o->ctx, o); break;
    case T_WAIT: ((void (WINAPI*)(void*, void*, void*, DWORD))o->cb)(&i, o->ctx, o, res); break;
    case T_IO: ((void (WINAPI*)(void*, void*, void*, ULONG, ULONG_PTR, void*))o->cb)(&i, o->ctx, ov, err, n, o); break;
    case T_BIND: ((void (WINAPI*)(DWORD, DWORD, void*))o->cb)(err, (DWORD)n, ov); break;
    }
    if (o->fin) ((void (WINAPI*)(void*, void*))o->fin)(&i, o->ctx);
    if (i.cs) LeaveCriticalSection(i.cs); if (i.mtx) ReleaseMutex(i.mtx); if (i.sem) ReleaseSemaphore(i.sem, i.n, 0); if (i.ev) SetEvent(i.ev);
    EnterCriticalSection(&tp); if (!i.left) { o->running--; if (!o->running && !o->pending) WakeAllConditionVariable(&o->done); } tp_gone(o); LeaveCriticalSection(&tp); if (i.mod) FreeLibrary(i.mod); (void)race;
}
static DWORD WINAPI tp_worker(void *a)
{
    TPOOL *p = a; EnterCriticalSection(&tp);
    for (;;) {
        TOBJ *o; u32 res; while (!p->head) { BOOL t; if (!p->max) goto out; p->idle++; t = SleepConditionVariableCS(&p->cv, &tp, 10000); p->idle--; if (!t && !p->head && p->threads > p->min) goto out; }
        o = p->head; res = o->result; p->head = o->qn; if (!p->head) p->tail = 0; o->qn = 0; if (--o->pending) { if (p->tail) p->tail->qn = o; else p->head = o; p->tail = o; } o->running++;
        LeaveCriticalSection(&tp); tp_call(o, res, 0, 0, 0); EnterCriticalSection(&tp);
    }
out: if (!--p->threads && !p->refs) HeapFree(GetProcessHeap(), 0, p); LeaveCriticalSection(&tp); return 0;
}
static DWORD WINAPI tp_help(void *a);
static void tp_start(void) { if (!tp_cpus) { SYSTEM_INFO s; GetSystemInfo(&s); tp_cpus = s.dwNumberOfProcessors; tp_def.next = tp_all; tp_all = &tp_def; } if (!tp_helper) tp_helper = tp_thread(tp_help, 0); }
static void tp_submit(TOBJ *o)                                  /* tp is held */
{
    TPOOL *p = o->p; tp_start(); if (!o->pending++) { if (p->tail) p->tail->qn = o; else p->head = o; p->tail = o; }
    if (p->idle) WakeConditionVariable(&p->cv); else if (p->threads < p->max && p->threads < 2 * tp_cpus + 2) { p->threads++; if (!tp_thread(tp_worker, p)) p->threads--; } else WakeConditionVariable(&tp_tick);      /* the helper adds threads slowly when all of them are busy for long */
}
static DWORD WINAPI tp_help(void *a)                            /* timers, and more threads for pools that stand still */
{
    EnterCriticalSection(&tp);
    for (;;) {
        u64 now = tp_now(), next = ~0ull; TOBJ **q, *o; TPOOL *p; DWORD ms = INFINITE;
        for (q = &tp_timers; (o = *q) != 0; ) { if (o->due <= now) { if (o->period) { o->due += o->period * 10000ull; if (o->due <= now) o->due = now + o->period * 10000ull; } else { *q = o->tn; o->tn = 0; o->armed = 0; tp_submit(o); continue; } tp_submit(o); } if (o->due < next) next = o->due; q = &o->tn; }
        if (next != ~0ull) { u64 d = (next - now + 9999) / 10000; ms = d > 0x7fffffff ? 0x7fffffff : (DWORD)d; }
        for (p = tp_all; p; p = p->next) if (p->head && !p->idle && p->threads < p->max) { if (a) { p->threads++; if (!tp_thread(tp_worker, p)) p->threads--; } if (ms > 100) ms = 100; a = (void*)2; }
        { BOOL t = SleepConditionVariableCS(&tp_tick, &tp, ms); a = !t && a ? (void*)1 : 0; }
    }
}
/* ---- objects ---- */
typedef struct { DWORD ver; TPOOL *pool; TGRP *grp; void *cancel; HMODULE race; void *act, *fin; DWORD fl, prio, size; } TENV;
static TOBJ *tp_obj(u32 kind, void *cb, void *ctx, void *env)
{
    TENV *e = env; TOBJ *o = tp_new(sizeof *o); if (!o) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; } o->kind = kind; o->cb = cb; o->ctx = ctx; o->p = &tp_def; o->due = ~0ull;
    if (e) { if (e->pool) o->p = e->pool; o->fin = e->fin; o->race = e->race; o->g = e->grp; o->gcancel = e->cancel; } EnterCriticalSection(&tp); tp_start(); o->p->refs++; if (o->g) { o->gn = o->g->list; o->gp = &o->g->list; if (o->gn) o->gn->gp = &o->gn; o->g->list = o; } LeaveCriticalSection(&tp); return o;
}
static void tp_disarm(TOBJ *o)
{
    TOBJ **q; if (o->kind == T_TIMER && o->armed) for (q = &tp_timers; *q; q = &(*q)->tn) if (*q == o) { *q = o->tn; o->tn = 0; break; }
    if (o->kind == T_WAIT && o->wt) { WTHR *w = o->wt; u32 i; for (i = 0; i < w->n; i++) if (w->o[i] == o) { w->o[i] = w->o[--w->n]; break; } o->wt = 0; o->gen++; SetEvent(w->wake); } o->armed = 0;
}
static void tp_close(TOBJ *o) { if (!o) return; EnterCriticalSection(&tp); tp_disarm(o); o->closed = 1; tp_gone(o); LeaveCriticalSection(&tp); }
static void tp_wait(TOBJ *o, BOOL cancel) { if (!o) return; EnterCriticalSection(&tp); if (cancel && o->pending && o->kind != T_IO) { tp_unq(o); o->pending = 0; } while (o->pending || o->running) SleepConditionVariableCS(&o->done, &tp, INFINITE); LeaveCriticalSection(&tp); }
#undef TrySubmitThreadpoolCallback
EXP BOOL WINAPI TrySubmitThreadpoolCallback(PTP_SIMPLE_CALLBACK f, PVOID c, PTP_CALLBACK_ENVIRON e) { TOBJ *o = tp_obj(T_SIMPLE, f, c, e); if (!o) return 0; EnterCriticalSection(&tp); o->closed = 1; tp_submit(o); LeaveCriticalSection(&tp); return 1; }
EXP PTP_WORK WINAPI CreateThreadpoolWork(PTP_WORK_CALLBACK f, PVOID c, PTP_CALLBACK_ENVIRON e) { return (PTP_WORK)tp_obj(T_WORK, f, c, e); }
EXP VOID WINAPI SubmitThreadpoolWork(PTP_WORK w) { EnterCriticalSection(&tp); tp_submit((TOBJ*)w); LeaveCriticalSection(&tp); }
EXP VOID WINAPI WaitForThreadpoolWorkCallbacks(PTP_WORK w, BOOL x) { tp_wait((TOBJ*)w, x); }
EXP VOID WINAPI CloseThreadpoolWork(PTP_WORK w) { tp_close((TOBJ*)w); }
EXP PTP_TIMER WINAPI CreateThreadpoolTimer(PTP_TIMER_CALLBACK f, PVOID c, PTP_CALLBACK_ENVIRON e) { return (PTP_TIMER)tp_obj(T_TIMER, f, c, e); }
static u64 tp_due(PFILETIME d) { LONGLONG v = (LONGLONG)((u64)d->dwHighDateTime << 32 | d->dwLowDateTime); FILETIME n; if (v <= 0) return tp_now() - v; GetSystemTimeAsFileTime(&n); v -= (LONGLONG)((u64)n.dwHighDateTime << 32 | n.dwLowDateTime); return tp_now() + (v > 0 ? v : 0); }
EXP BOOL WINAPI SetThreadpoolTimerEx(PTP_TIMER t, PFILETIME d, DWORD period, DWORD win) { TOBJ *o = (TOBJ*)t; BOOL was; EnterCriticalSection(&tp); was = o->armed; tp_disarm(o); if (d) { o->due = tp_due(d); o->period = period; o->armed = 1; o->tn = tp_timers; tp_timers = o; tp_start(); WakeConditionVariable(&tp_tick); } LeaveCriticalSection(&tp); return was; }
EXP VOID WINAPI SetThreadpoolTimer(PTP_TIMER t, PFILETIME d, DWORD period, DWORD win) { SetThreadpoolTimerEx(t, d, period, win); }
EXP BOOL WINAPI IsThreadpoolTimerSet(PTP_TIMER t) { return ((TOBJ*)t)->armed; }
EXP VOID WINAPI WaitForThreadpoolTimerCallbacks(PTP_TIMER t, BOOL x) { tp_wait((TOBJ*)t, x); }
EXP VOID WINAPI CloseThreadpoolTimer(PTP_TIMER t) { tp_close((TOBJ*)t); }
/* ---- waits: threads that wait for up to 60 objects each ---- */
static DWORD WINAPI tp_waiter(void *a)
{
    WTHR *w = a; HANDLE h[WMAX + 1]; TOBJ *o[WMAX + 1]; u32 g[WMAX + 1], n, i; DWORD r, ms;
    for (;;) {
        u64 now, next = ~0ull; EnterCriticalSection(&tp); now = tp_now(); h[0] = w->wake;
        for (n = 1, i = 0; i < w->n; ) { TOBJ *x = w->o[i]; if (x->due <= now) { w->o[i] = w->o[--w->n]; x->wt = 0; x->armed = 0; x->gen++; x->result = WAIT_TIMEOUT; tp_submit(x); continue; } if (x->due < next) next = x->due; h[n] = x->h; o[n] = x; g[n++] = x->gen; i++; }
        LeaveCriticalSection(&tp); ms = next == ~0ull ? INFINITE : (DWORD)((next - now + 9999) / 10000 > 0x7fffffff ? 0x7fffffff : (next - now + 9999) / 10000);
        r = WaitForMultipleObjects(n, h, 0, ms); if (r == WAIT_TIMEOUT) continue;
        if (r == WAIT_FAILED) { for (i = 1; i < n; i++) if (WaitForSingleObject(h[i], 0) == WAIT_FAILED) break; if (i == n) { Sleep(10); continue; } } else { r = r >= WAIT_ABANDONED_0 ? r - WAIT_ABANDONED_0 : r - WAIT_OBJECT_0; if (!r || r >= n) continue; i = r; }
        EnterCriticalSection(&tp); { u32 k; for (k = 0; k < w->n; k++) if (w->o[k] == o[i] && o[i]->gen == g[i]) { TOBJ *x = o[i]; w->o[k] = w->o[--w->n]; x->wt = 0; x->armed = 0; x->gen++; if (r != WAIT_FAILED) { x->result = WAIT_OBJECT_0; tp_submit(x); } break; } } LeaveCriticalSection(&tp);
    }
}
EXP PTP_WAIT WINAPI CreateThreadpoolWait(PTP_WAIT_CALLBACK f, PVOID c, PTP_CALLBACK_ENVIRON e) { return (PTP_WAIT)tp_obj(T_WAIT, f, c, e); }
EXP BOOL WINAPI SetThreadpoolWaitEx(PTP_WAIT t, HANDLE h, PFILETIME d, PVOID r)
{
    TOBJ *o = (TOBJ*)t; WTHR *w; BOOL was; EnterCriticalSection(&tp); was = o->armed; tp_disarm(o);
    if (h) { for (w = tp_waits; w && w->n == WMAX; w = w->next) ; if (!w && (w = tp_new(sizeof *w)) != 0) { w->wake = CreateEventW(0, 0, 0, 0); if (!w->wake || !tp_thread(tp_waiter, w)) { if (w->wake) CloseHandle(w->wake); HeapFree(GetProcessHeap(), 0, w); w = 0; } else { w->next = tp_waits; tp_waits = w; } }
        if (w) { o->h = h; o->due = d ? tp_due(d) : ~0ull; o->wt = w; o->armed = 1; o->gen++; w->o[w->n++] = o; SetEvent(w->wake); } } LeaveCriticalSection(&tp); return was;
}
EXP VOID WINAPI SetThreadpoolWait(PTP_WAIT t, HANDLE h, PFILETIME d) { SetThreadpoolWaitEx(t, h, d, 0); }
EXP VOID WINAPI WaitForThreadpoolWaitCallbacks(PTP_WAIT t, BOOL x) { tp_wait((TOBJ*)t, x); }
EXP VOID WINAPI CloseThreadpoolWait(PTP_WAIT t) { tp_close((TOBJ*)t); }
/* ---- files ---- */
static DWORD WINAPI tp_io(void *a)
{
    for (;;) {
        DWORD n = 0, e = 0; ULONG_PTR key = 0; OVERLAPPED *ov = 0; TOBJ *o; BOOL more; EnterCriticalSection(&tp); tp_ioidle++; LeaveCriticalSection(&tp);
        if (!GetQueuedCompletionStatus(tp_port, &n, &key, &ov, INFINITE)) { e = GetLastError(); if (!ov) { Sleep(10); key = 0; } } o = (TOBJ*)key;
        EnterCriticalSection(&tp); more = !--tp_ioidle && tp_iothr < 32; if (more) tp_iothr++; if (o) { if (o->pending) o->pending--; o->running++; } LeaveCriticalSection(&tp);
        if (more && !tp_thread(tp_io, 0)) { EnterCriticalSection(&tp); tp_iothr--; LeaveCriticalSection(&tp); } if (o) tp_call(o, 0, ov, e, n);
    }
}
static BOOL tp_ioport(void) { BOOL r; EnterCriticalSection(&tp); if (!tp_port) tp_port = CreateIoCompletionPort(INVALID_HANDLE_VALUE, 0, 0, 0); if (tp_port && !tp_iothr) { tp_iothr = 1; if (!tp_thread(tp_io, 0)) tp_iothr = 0; } r = tp_port && tp_iothr; LeaveCriticalSection(&tp); return r; }
EXP PTP_IO WINAPI CreateThreadpoolIo(HANDLE f, PTP_WIN32_IO_CALLBACK cb, PVOID c, PTP_CALLBACK_ENVIRON e) { TOBJ *o; if (!tp_ioport() || !(o = tp_obj(T_IO, cb, c, e))) return 0; o->h = f; if (!CreateIoCompletionPort(f, tp_port, (ULONG_PTR)o, 0)) { DWORD er = GetLastError(); tp_close(o); SetLastError(er); return 0; } return (PTP_IO)o; }
EXP VOID WINAPI StartThreadpoolIo(PTP_IO i) { EnterCriticalSection(&tp); ((TOBJ*)i)->pending++; LeaveCriticalSection(&tp); }
EXP VOID WINAPI CancelThreadpoolIo(PTP_IO i) { TOBJ *o = (TOBJ*)i; EnterCriticalSection(&tp); if (o->pending) o->pending--; if (!o->pending && !o->running) WakeAllConditionVariable(&o->done); tp_gone(o); LeaveCriticalSection(&tp); }
EXP VOID WINAPI WaitForThreadpoolIoCallbacks(PTP_IO i, BOOL x) { tp_wait((TOBJ*)i, x); }
EXP VOID WINAPI CloseThreadpoolIo(PTP_IO i) { tp_close((TOBJ*)i); }
EXP BOOL WINAPI BindIoCompletionCallback(HANDLE f, LPOVERLAPPED_COMPLETION_ROUTINE cb, ULONG fl) { TOBJ *o; if (!tp_ioport() || !(o = tp_obj(T_BIND, cb, 0, 0))) return 0; if (CreateIoCompletionPort(f, tp_port, (ULONG_PTR)o, 0)) return 1; { DWORD er = GetLastError(); tp_close(o); SetLastError(er); } return 0; }
/* ---- pools, groups, what a callback may ask for ---- */
EXP PTP_POOL WINAPI CreateThreadpool(PVOID r) { TPOOL *p = tp_new(sizeof *p); if (!p) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return 0; } p->refs = 1; p->max = 64; EnterCriticalSection(&tp); tp_start(); p->next = tp_all; tp_all = p; LeaveCriticalSection(&tp); return (PTP_POOL)p; }
EXP VOID WINAPI CloseThreadpool(PTP_POOL p) { EnterCriticalSection(&tp); tp_pdrop((TPOOL*)p); LeaveCriticalSection(&tp); }
EXP VOID WINAPI SetThreadpoolThreadMaximum(PTP_POOL p, DWORD n) { ((TPOOL*)p)->max = n ? n : 1; }
EXP BOOL WINAPI SetThreadpoolThreadMinimum(PTP_POOL q, DWORD n) { TPOOL *p = (TPOOL*)q; EnterCriticalSection(&tp); p->min = n; if (p->max < n) p->max = n; while (p->threads < n) { p->threads++; if (!tp_thread(tp_worker, p)) { p->threads--; break; } } n = p->threads >= n; LeaveCriticalSection(&tp); return n; }
EXP PTP_CLEANUP_GROUP WINAPI CreateThreadpoolCleanupGroup(void) { return (PTP_CLEANUP_GROUP)tp_new(sizeof(TGRP)); }
EXP VOID WINAPI CloseThreadpoolCleanupGroup(PTP_CLEANUP_GROUP g) { HeapFree(GetProcessHeap(), 0, g); }
EXP VOID WINAPI CloseThreadpoolCleanupGroupMembers(PTP_CLEANUP_GROUP g0, BOOL cancel, PVOID cc)
{
    TGRP *g = (TGRP*)g0; TOBJ *o; EnterCriticalSection(&tp);
    while ((o = g->list) != 0) { u32 k = 0; g->list = o->gn; if (o->gn) o->gn->gp = &g->list; o->g = 0; o->gn = 0; tp_disarm(o); if (cancel && o->kind != T_IO) { k = o->pending; if (k) tp_unq(o); o->pending = 0; } o->running++;      /* (held) */
        if (k && o->gcancel) { LeaveCriticalSection(&tp); ((void (WINAPI*)(void*, void*))o->gcancel)(o->ctx, cc); EnterCriticalSection(&tp); } while (o->pending || o->running > 1) SleepConditionVariableCS(&o->done, &tp, 20); o->running--; o->closed = 1; tp_gone(o); }
    LeaveCriticalSection(&tp);
}
EXP BOOL WINAPI CallbackMayRunLong(PTP_CALLBACK_INSTANCE i) { TPOOL *p = ((TINST*)i)->o->p; BOOL r; EnterCriticalSection(&tp); r = p->threads < p->max; if (r && !p->idle) { p->threads++; if (!tp_thread(tp_worker, p)) { p->threads--; r = 0; } } LeaveCriticalSection(&tp); return r; }
EXP VOID WINAPI DisassociateCurrentThreadFromCallback(PTP_CALLBACK_INSTANCE i) { TINST *t = (TINST*)i; TOBJ *o = t->o; EnterCriticalSection(&tp); if (!t->left) { t->left = 1; if (!--o->running && !o->pending) WakeAllConditionVariable(&o->done); if (o->closed) o->closed = 1; } LeaveCriticalSection(&tp); }
EXP VOID WINAPI SetEventWhenCallbackReturns(PTP_CALLBACK_INSTANCE i, HANDLE h) { ((TINST*)i)->ev = h; }
EXP VOID WINAPI ReleaseSemaphoreWhenCallbackReturns(PTP_CALLBACK_INSTANCE i, HANDLE h, DWORD n) { ((TINST*)i)->sem = h; ((TINST*)i)->n = n; }
EXP VOID WINAPI ReleaseMutexWhenCallbackReturns(PTP_CALLBACK_INSTANCE i, HANDLE h) { ((TINST*)i)->mtx = h; }
EXP VOID WINAPI LeaveCriticalSectionWhenCallbackReturns(PTP_CALLBACK_INSTANCE i, PCRITICAL_SECTION c) { ((TINST*)i)->cs = c; }
EXP VOID WINAPI FreeLibraryWhenCallbackReturns(PTP_CALLBACK_INSTANCE i, HMODULE m) { ((TINST*)i)->mod = m; }
