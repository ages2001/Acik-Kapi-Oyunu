/*
 * wrtthr.c - RetroExtender's Windows Runtime: work on other threads, timers
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * ThreadPool.RunAsync gives each piece of work a thread of its own (programs
 * keep whole loops in there, a pool would only stand in the way); a
 * ThreadPoolTimer is a thread that waits.  DispatcherTimer (XAML) is a timer
 * of the window's thread.
 */
#include "wrt.h"
#include "wrtcore.h"
#include "../common/rexlegacy.h"

#define INV1(h, a) (((HRESULT (WINAPI *)(void *, void *))VT(h)[3])((h), (a)))
static void mta(int on) { typedef HRESULT (WINAPI *P)(int); if (on) { P f = (P)wrt_shim("RoInitialize"); if (f) f(1); } else { FARPROC u = wrt_shim("RoUninitialize"); if (u) u(); } }

/* ---- ThreadPool ------------------------------------------------------------------------ */
typedef struct { IUnknown *h; int prio; } WORK;
static void work(WO *op, void *ctx)
{
    WORK *w = (WORK *)ctx; HRESULT hr;
    if (w->prio < 0) SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);       /* (a high one stays normal: games draw on such a thread without a pause, where a graphics card would make them wait; one processor would have no time left for the window - seen with xglapp on NT 3.1) */
    mta(1); hr = INV1(w->h, wo_def(op)); if (FAILED(hr)) wrt_log("the work item answered %08lX", hr);
    wa_done(op, hr, NULL);                                   /* (one that was cancelled stays so) */
    RELEASE(w->h); wrt_free(w); mta(0);
}
static HRESULT WINAPI tp_run2(WF *t, IUnknown *h, int prio, void **out)
{
    WORK *w; HRESULT hr; (void)t;
    if (!out) return E_POINTER;
    *out = NULL; if (!h) return E_INVALIDARG;
    if ((w = (WORK *)wrt_alloc(sizeof *w)) == NULL) return E_OUTOFMEMORY;
    ADDREF(h); w->h = h; w->prio = prio;
    if (FAILED(hr = wa_run(NULL, work, w, out))) { RELEASE(h); wrt_free(w); }
    return hr;
}
static HRESULT WINAPI tp_run(WF *t, IUnknown *h, void **out) { return tp_run2(t, h, 0, out); }
static HRESULT WINAPI tp_run3(WF *t, IUnknown *h, int prio, DWORD opt, void **out) { (void)opt; return tp_run2(t, h, prio, out); }
static const WM M_TP[] = { { "RunAsync#6", (void *)tp_run }, { "RunAsync#7", (void *)tp_run2 }, { "RunAsync#8", (void *)tp_run3 }, { NULL, NULL } };

/* ---- ThreadPoolTimer ---------------------------------------------------------------------- */
typedef struct { IUnknown *h, *gone; HANDLE stop; DWORD ms; int again; } TIMR;
static DWORD WINAPI tick(LPVOID p)
{
    WO *o = (WO *)p; TIMR *q = (TIMR *)o->d;
    mta(1);
    while (WaitForSingleObject(q->stop, q->ms) == WAIT_TIMEOUT) { INV1(q->h, wo_def(o)); if (!q->again) break; }
    if (q->gone) INV1(q->gone, wo_def(o));
    wo_rel(o); mta(0);
    return 0;
}
static void tm_fin(WO *o) { TIMR *q = (TIMR *)o->d; if (!q) return; if (q->h) RELEASE(q->h); if (q->gone) RELEASE(q->gone); if (q->stop) CloseHandle(q->stop); wrt_free(q); }
static HRESULT timer(IUnknown *h, LONGLONG span, IUnknown *gone, int again, void **out)
{
    WO *o; TIMR *q; HANDLE t; DWORD id;
    if (!out) return E_POINTER;
    *out = NULL; if (!h || span < 0) return E_INVALIDARG;
    if ((o = wo_new("Windows.System.Threading.ThreadPoolTimer")) == NULL) return E_OUTOFMEMORY;
    if ((q = (TIMR *)wrt_alloc(sizeof *q)) == NULL) { wo_rel(o); return E_OUTOFMEMORY; }
    ADDREF(h); q->h = h; if (gone) { ADDREF(gone); q->gone = gone; } q->ms = (DWORD)(span / 10000); if (!q->ms && again) q->ms = 1; q->again = again; q->stop = CreateEventA(NULL, TRUE, FALSE, NULL); o->d = q; o->fin = tm_fin;
    { LONGLONG z = again ? span : 0; wrt_put(o, "Period", 'v', &z, 8); } wrt_put(o, "Delay", 'v', &span, 8);
    wo_ref(o); t = CreateThread(NULL, 0, tick, o, 0, &id); if (!t) { wo_rel(o); wo_rel(o); return E_OUTOFMEMORY; }
    CloseHandle(t);
    return wo_out(o, out);
}
static HRESULT WINAPI tt_per(WF *t, IUnknown *h, LONGLONG s, void **out) { (void)t; return timer(h, s, NULL, s > 0, out); }
static HRESULT WINAPI tt_one(WF *t, IUnknown *h, LONGLONG s, void **out) { (void)t; return timer(h, s, NULL, 0, out); }
static HRESULT WINAPI tt_per2(WF *t, IUnknown *h, LONGLONG s, IUnknown *g, void **out) { (void)t; return timer(h, s, g, s > 0, out); }
static HRESULT WINAPI tt_one2(WF *t, IUnknown *h, LONGLONG s, IUnknown *g, void **out) { (void)t; return timer(h, s, g, 0, out); }
static HRESULT WINAPI tm_cancel(WF *t) { SetEvent(((TIMR *)t->o->d)->stop); return S_OK; }
static const WM M_TTS[] = { { "CreatePeriodicTimer#6", (void *)tt_per }, { "CreateTimer#7", (void *)tt_one }, { "CreatePeriodicTimer#8", (void *)tt_per2 }, { "CreateTimer#9", (void *)tt_one2 }, { NULL, NULL } };
static const WM M_TT[] = { { "Cancel", (void *)tm_cancel }, { NULL, NULL } };

/* ---- DispatcherTimer -------------------------------------------------------------------------- */
#define NDT 64
static struct { UINT id; WO *o; } g_dt[NDT];
static VOID CALLBACK dt_proc(HWND h, UINT m, UINT id, DWORD tm)
{
    int i; WO *o = NULL; (void)h; (void)m; (void)tm;
    wrt_lock(); for (i = 0; i < NDT; i++) if (g_dt[i].o && g_dt[i].id == id) { o = g_dt[i].o; wo_ref(o); break; } wrt_unlock();
    if (!o) { KillTimer(NULL, id); return; }
    if (wrt_prop(o, "*q") && !wrt_get_i(o, "IsRepeating", 1)) { KillTimer(NULL, id); wrt_lock(); if (g_dt[i].o == o) { g_dt[i].o = NULL; wrt_unlock(); wo_rel(o); } else wrt_unlock(); }          /* (a DispatcherQueueTimer for one time) */
    wrt_fire_own(o, "Tick", NULL); wo_rel(o);
}
static HRESULT WINAPI dt_stop(WF *t)
{
    int i; for (i = 0; i < NDT; i++) if (g_dt[i].o == t->o) { KillTimer(NULL, g_dt[i].id); wrt_lock(); g_dt[i].o = NULL; wrt_unlock(); wo_rel(t->o); break; }
    return S_OK;
}
static HRESULT WINAPI dt_start(WF *t)
{
    LONGLONG s = 0; int i; UINT ms;
    wo_ref(t->o); dt_stop(t); wrt_get(t->o, "Interval", &s, 8); ms = (UINT)(s / 10000); if (!ms) ms = 1;
    for (i = 0; i < NDT; i++) if (!g_dt[i].o) { g_dt[i].id = SetTimer(NULL, 0, ms, (TIMERPROC)dt_proc); if (!g_dt[i].id) break; wo_ref(t->o); g_dt[i].o = t->o; wo_rel(t->o); return S_OK; }
    wo_rel(t->o);
    return E_OUTOFMEMORY;
}
static HRESULT WINAPI dt_on(WF *t, BYTE *out) { int i; if (!out) return E_POINTER; *out = 0; for (i = 0; i < NDT; i++) if (g_dt[i].o == t->o) *out = 1; return S_OK; }
static HRESULT WINAPI dt_set(WF *t, LONGLONG s) { BYTE on; if (s < 0) return E_INVALIDARG; wrt_put(t->o, "Interval", 'v', &s, 8); dt_on(t, &on); return on ? dt_start(t) : S_OK; }
static const WM M_DT[] = { { "Start", (void *)dt_start }, { "Stop", (void *)dt_stop }, { "get_IsEnabled", (void *)dt_on }, { "put_Interval", (void *)dt_set }, { NULL, NULL } };

/* ---- DispatcherQueue: the same queue as the CoreDispatcher's ------------------------------------- */
#define WSQ "Windows.System."
static HRESULT WINAPI dq_cur(WF *t, void **out)
{
    CVIEW *v = wc_view(); WO *q; (void)t; if (!out) return E_POINTER; *out = NULL; if (!v || !v->disp) return S_OK;          /* NULL: this thread has none */
    if ((q = wo_of(wrt_get_o(v->disp, "*dq"))) == NULL) { if ((q = wo_new(WSQ "DispatcherQueue")) == NULL) return E_OUTOFMEMORY; wrt_put_i(q, "*v", (int)v); wrt_put_own(v->disp, "*dq", q); q = wo_of(wrt_get_o(v->disp, "*dq")); }
    return wo_give(q, out);
}
static HRESULT WINAPI dq_put(WF *t, void *h, BYTE *ok) { CVIEW *v = (CVIEW *)wrt_get_i(t->o, "*v", 0); if (!ok) return E_POINTER; *ok = (BYTE)(v && h ? wc_post(v, 0, h) : 0); return S_OK; }
static HRESULT WINAPI dq_putp(WF *t, int p, void *h, BYTE *ok) { CVIEW *v = (CVIEW *)wrt_get_i(t->o, "*v", 0); if (!ok) return E_POINTER; *ok = (BYTE)(v && h ? wc_post(v, p < 0 ? -1 : p > 0 ? 1 : 0, h) : 0); return S_OK; }
static HRESULT WINAPI dq_here(WF *t, BYTE *ok) { if (!ok) return E_POINTER; *ok = (BYTE)((CVIEW *)wrt_get_i(t->o, "*v", 0) == wc_view()); return S_OK; }
static HRESULT WINAPI dq_timer(WF *t, void **out) { WO *o; BYTE y = 1; (void)t; if (!out) return E_POINTER; *out = NULL; if ((o = wo_new(WSQ "DispatcherQueueTimer")) == NULL) return E_OUTOFMEMORY; wrt_put_i(o, "*q", 1); wrt_put(o, "IsRepeating", 'b', &y, 1); return wo_out(o, out); }
static const WM M_DQ[] = { { "CreateTimer", (void *)dq_timer }, { "TryEnqueue#7", (void *)dq_put }, { "TryEnqueue#8", (void *)dq_putp }, { NULL, NULL } };
static const WM M_DQ2[] = { { "get_HasThreadAccess", (void *)dq_here }, { NULL, NULL } };
static const WM M_DQS[] = { { "GetForCurrentThread", (void *)dq_cur }, { NULL, NULL } };
static const WM M_DQT[] = { { "Start", (void *)dt_start }, { "Stop", (void *)dt_stop }, { "get_IsRunning", (void *)dt_on }, { "put_Interval", (void *)dt_set }, { NULL, NULL } };

const WI wrt_i_thr[] = { { WSQ "IDispatcherQueue", M_DQ, 0 }, { WSQ "IDispatcherQueue2", M_DQ2, 0 }, { WSQ "IDispatcherQueueStatics", M_DQS, 0 }, { WSQ "IDispatcherQueueTimer", M_DQT, 0 }, { "Windows.System.Threading.IThreadPoolStatics", M_TP, 0 }, { "Windows.System.Threading.IThreadPoolTimerStatics", M_TTS, 0 }, { "Windows.System.Threading.IThreadPoolTimer", M_TT, 0 }, { "Windows.UI.Xaml.IDispatcherTimer", M_DT, 0 }, { NULL, NULL, 0 } };
const WC wrt_c_thr[] = { { "Windows.UI.Xaml.DispatcherTimer", NULL, 1 }, { WSQ "DispatcherQueue", NULL, 1 }, { WSQ "DispatcherQueueTimer", NULL, 1 }, { NULL, NULL, 0 } };
