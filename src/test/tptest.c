/*
 * tptest.c - guest probe: waiting on addresses, barriers, the thread pool, registered waits
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     TPTEST.EXE OUT [REXSHIM.DLL]        (see rxt.h)
 *
 * What each check expects is what Windows documents; the same program under
 * Wine (no DLL named) shows whether the check itself is right.
 */
#include "rxt.h"

typedef BOOL (WINAPI *P_WOA)(volatile void *, void *, SIZE_T, DWORD);
typedef void (WINAPI *P_WAKE)(void *);
typedef void (WINAPI *P_V1)(PVOID); typedef void (WINAPI *P_V2)(PVOID, DWORD); typedef PVOID (WINAPI *P_NEW3)(PVOID, PVOID, PVOID);
typedef BOOL (WINAPI *P_B3)(PVOID, PVOID, PVOID); typedef PVOID (WINAPI *P_NEW1)(PVOID); typedef PVOID (WINAPI *P_NEW0)(void); typedef BOOL (WINAPI *P_B1)(PVOID); typedef BOOL (WINAPI *P_B2)(PVOID, DWORD);
typedef void (WINAPI *P_ST)(PVOID, FILETIME *, DWORD, DWORD); typedef BOOL (WINAPI *P_STX)(PVOID, FILETIME *, DWORD, DWORD); typedef void (WINAPI *P_SW)(PVOID, HANDLE, FILETIME *); typedef void (WINAPI *P_CGM)(PVOID, BOOL, PVOID);
typedef void (WINAPI *P_VH)(PVOID, HANDLE); typedef void (WINAPI *P_VHN)(PVOID, HANDLE, DWORD); typedef void (WINAPI *P_VCS)(PVOID, CRITICAL_SECTION *);
typedef PVOID (WINAPI *P_NEWIO)(HANDLE, PVOID, PVOID, PVOID);
typedef BOOL (WINAPI *P_RW)(PHANDLE, HANDLE, PVOID, PVOID, ULONG, ULONG); typedef BOOL (WINAPI *P_UW)(HANDLE, HANDLE);
typedef BOOL (WINAPI *P_BI)(PVOID, LONG, LONG); typedef BOOL (WINAPI *P_BE)(PVOID, DWORD);
typedef struct { DWORD Version; PVOID Pool, Group, Cancel, RaceDll, ActCtx, Final; DWORD Flags; DWORD Priority, Size; } ENV;

static P_WOA woa; static P_WAKE w1, wa;
static volatile LONG g_val, g_in, g_out;
static CRITICAL_SECTION g_cs;
static LONG add(volatile LONG *p, LONG d) { LONG r; EnterCriticalSection(&g_cs); r = *p += d; LeaveCriticalSection(&g_cs); return r; }

static DWORD WINAPI waiter(LPVOID p)
{
    LONG old = (LONG)(ULONG_PTR)p;
    add(&g_in, 1);
    while (g_val == old) if (!woa(&g_val, &old, 4, 20000)) { add(&g_out, 1000); return 0; }
    add(&g_out, 1);
    return 0;
}
static HANDLE go(LPTHREAD_START_ROUTINE f, void *p) { DWORD id; return CreateThread(NULL, 0, f, p, 0, &id); }

static void t_addr(void)
{
    HANDLE t[8]; int i; LONG v, c; WORD s = 5, s2 = 5; BYTE b = 1, b2 = 2; ULONGLONG q = 7, q2 = 7; DWORD t0, d;
    woa = (P_WOA)t_fn("WaitOnAddress"); w1 = (P_WAKE)t_fn("WakeByAddressSingle"); wa = (P_WAKE)t_fn("WakeByAddressAll");
    if (!woa || !w1 || !wa) return;
    v = 1; c = 2;
    OK1(woa(&v, &c, 4, INFINITE), "another value: no wait");
    OK1(woa(&b, &b2, 1, INFINITE), "another byte: no wait");
    c = 1; SetLastError(0); t0 = GetTickCount();
    OK1(!woa(&v, &c, 4, 100), "same value, 100 ms: must time out"); d = GetTickCount() - t0;
    OK2(GetLastError() == ERROR_TIMEOUT, "error %lu", GetLastError()); OK2(d >= 80 && d < 3000, "waited %lu ms", d);
    SetLastError(0); OK1(!woa(&s, &s2, 2, 0) && GetLastError() == ERROR_TIMEOUT, "word, no time");
    SetLastError(0); OK1(!woa(&q, &q2, 8, 10) && GetLastError() == ERROR_TIMEOUT, "8 bytes");
    SetLastError(0); OK1(!woa(&v, &c, 3, 10), "size 3 must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "size 3: error %lu", GetLastError());
    w1(&v); wa(&v);                                       /* nobody waits: nothing happens, and nothing is kept */
    SetLastError(0); OK1(!woa(&v, &c, 4, 30), "an earlier wake-up is not kept");
    g_val = 5; g_in = g_out = 0;
    for (i = 0; i < 8; i++) t[i] = go(waiter, (void *)5);
    while (g_in < 8) Sleep(1);
    Sleep(200); OK2(g_out == 0, "left early: %ld", g_out);
    wa((void *)&g_val); Sleep(150); OK2(g_out == 0, "woken without a change: they look again, %ld left", g_out);
    g_val = 6; w1((void *)&g_val); Sleep(300); OK2(g_out == 1, "one woken: %ld", g_out);
    wa((void *)&g_val); WaitForMultipleObjects(8, t, TRUE, 10000); OK2(g_out == 8, "all woken: %ld", g_out);
    for (i = 0; i < 8; i++) CloseHandle(t[i]);
}

static P_BE be; static char g_bar[64]; static volatile LONG g_firsts, g_wrongorder, g_round;
static DWORD WINAPI barrier(LPVOID p)
{
    int i; (void)p;
    for (i = 0; i < 200; i++) {
        if (g_round != i) add(&g_wrongorder, 1);
        if (be(g_bar, 0)) { add(&g_firsts, 1); g_round = i + 1; }
        be(g_bar, 0);
    }
    return 0;
}
static void t_barrier(void)
{
    P_BI bi = (P_BI)t_fn("InitializeSynchronizationBarrier"); P_B1 bd = (P_B1)t_fn("DeleteSynchronizationBarrier"); HANDLE t[4]; int i; DWORD r;
    be = (P_BE)t_fn("EnterSynchronizationBarrier");
    if (!bi || !bd || !be) return;
    SetLastError(0); OK1(!bi(g_bar, 0, -1), "no threads: must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError());
    OK1(bi(g_bar, 4, -1), "Initialize");
    for (i = 0; i < 4; i++) t[i] = go(barrier, NULL);
    r = WaitForMultipleObjects(4, t, TRUE, 60000); OK4(r == WAIT_OBJECT_0, "the threads end: %lu, error %lu, first handle %lx", r, GetLastError(), (DWORD)(ULONG_PTR)t[0]); for (i = 0; i < 4; i++) CloseHandle(t[i]);
    OK2(g_firsts == 200, "one thread per round is told TRUE: %ld of 200", g_firsts); OK2(g_wrongorder == 0, "%ld threads in the wrong round", g_wrongorder);
    OK1(bd(g_bar), "Delete");
    OK1(bi(g_bar, 1, -1) && be(g_bar, 0) && be(g_bar, 0) && bd(g_bar), "a barrier for one");
}

/* ---- the pool ---- */
static volatile LONG g_cnt, g_max, g_now, g_final, g_canc, g_res, g_arg; static HANDLE g_ev, g_gate;
static P_VH p_setev, p_relmx; static P_VHN p_relsem; static P_VCS p_leave; static P_B1 p_long; static P_V1 p_dis;
static void CALLBACK cb_work(PVOID in, PVOID ctx, PVOID w)
{
    LONG n = add(&g_now, 1); (void)in; (void)w;
    EnterCriticalSection(&g_cs); if (n > g_max) g_max = n; LeaveCriticalSection(&g_cs);
    if (ctx) Sleep((DWORD)(ULONG_PTR)ctx);
    add(&g_now, -1); add(&g_cnt, 1);
}
static void CALLBACK cb_simple(PVOID in, PVOID ctx) { (void)in; add(&g_cnt, (LONG)(ULONG_PTR)ctx); }
static void CALLBACK cb_final(PVOID in, PVOID ctx) { (void)in; (void)ctx; add(&g_final, 1); }
static void CALLBACK cb_canc(PVOID octx, PVOID cctx) { add(&g_canc, 1); if ((ULONG_PTR)cctx == 77) g_arg = (LONG)(ULONG_PTR)octx; }
static void CALLBACK cb_gate(PVOID in, PVOID ctx, PVOID w) { (void)in; (void)ctx; (void)w; add(&g_now, 1); WaitForSingleObject(g_gate, 20000); add(&g_cnt, 1); add(&g_now, -1); }
static void CALLBACK cb_ev(PVOID in, PVOID ctx, PVOID w) { (void)ctx; (void)w; p_setev(in, g_ev); Sleep(100); add(&g_cnt, 1); }
static void CALLBACK cb_dis(PVOID in, PVOID ctx, PVOID w) { (void)ctx; (void)w; p_dis(in); SetEvent(g_ev); WaitForSingleObject(g_gate, 20000); add(&g_cnt, 1); }
static void CALLBACK cb_long(PVOID in, PVOID ctx, PVOID w) { (void)ctx; (void)w; g_res = p_long(in); add(&g_now, 1); WaitForSingleObject(g_gate, 20000); add(&g_cnt, 1); }
static CRITICAL_SECTION g_cs2; static HANDLE g_mx, g_sem;
static void CALLBACK cb_clean(PVOID in, PVOID ctx, PVOID w)
{ (void)ctx; (void)w; EnterCriticalSection(&g_cs2); p_leave(in, &g_cs2); WaitForSingleObject(g_mx, 1000); p_relmx(in, g_mx); p_relsem(in, g_sem, 3); p_setev(in, g_ev); }

static P_NEW3 newwork; static P_V1 post, closework; static P_V2 waitwork;
static void t_work(void)
{
    P_B3 simple = (P_B3)t_fn("TrySubmitThreadpoolCallback"); P_NEW1 newpool = (P_NEW1)t_fn("CreateThreadpool"); P_V1 closepool = (P_V1)t_fn("CloseThreadpool");
    P_V2 maxt = (P_V2)t_fn("SetThreadpoolThreadMaximum"); P_B2 mint = (P_B2)t_fn("SetThreadpoolThreadMinimum");
    PVOID w, w2, pool; int i; ENV e; DWORD t0;
    newwork = (P_NEW3)t_fn("CreateThreadpoolWork"); post = (P_V1)t_fn("SubmitThreadpoolWork"); closework = (P_V1)t_fn("CloseThreadpoolWork"); waitwork = (P_V2)t_fn("WaitForThreadpoolWorkCallbacks");
    p_setev = (P_VH)t_fn("SetEventWhenCallbackReturns"); p_relmx = (P_VH)t_fn("ReleaseMutexWhenCallbackReturns"); p_relsem = (P_VHN)t_fn("ReleaseSemaphoreWhenCallbackReturns");
    p_leave = (P_VCS)t_fn("LeaveCriticalSectionWhenCallbackReturns"); p_long = (P_B1)t_fn("CallbackMayRunLong"); p_dis = (P_V1)t_fn("DisassociateCurrentThreadFromCallback");
    if (!simple || !newpool || !newwork || !post || !waitwork || !closework || !maxt || !mint) return;
    g_ev = CreateEventA(NULL, FALSE, FALSE, NULL); g_gate = CreateEventA(NULL, TRUE, FALSE, NULL);
    /* work */
    g_cnt = g_max = 0; w = newwork((PVOID)cb_work, NULL, NULL); OK1(w != NULL, "CreateThreadpoolWork");
    for (i = 0; i < 500; i++) post(w);
    waitwork(w, FALSE); OK2(g_cnt == 500, "500 work callbacks: %ld", g_cnt); closework(w);
    g_cnt = 0; for (i = 0; i < 50; i++) OK1(simple((PVOID)cb_simple, (PVOID)2, NULL), "TrySubmit");
    for (i = 0; g_cnt < 100 && i < 500; i++) Sleep(10);
    OK2(g_cnt == 100, "simple callbacks: %ld", g_cnt);
    /* a pool with at most 3 threads */
    pool = newpool(NULL); OK1(pool != NULL, "CreateThreadpool");
    maxt(pool, 3); OK1(mint(pool, 2), "SetThreadpoolThreadMinimum");
    memset(&e, 0, sizeof e); e.Version = 1; e.Pool = pool; e.Final = (PVOID)cb_final;
    g_cnt = g_max = g_final = 0; w = newwork((PVOID)cb_work, (PVOID)30, &e); OK1(w != NULL, "work in a pool");
    for (i = 0; i < 20; i++) post(w);
    waitwork(w, FALSE); OK2(g_cnt == 20, "20 callbacks in the pool: %ld", g_cnt); OK2(g_max <= 3 && g_max >= 2, "at most 3 at a time: %ld", g_max); OK2(g_final == 20, "finalization callback after each: %ld", g_final);
    /* cancelling what has not begun */
    ResetEvent(g_gate); g_cnt = g_now = 0; w2 = newwork((PVOID)cb_gate, NULL, &e);
    for (i = 0; i < 10; i++) post(w2);
    for (i = 0; g_now < 3 && i < 500; i++) Sleep(10);
    OK2(g_now == 3, "3 running: %ld", g_now);
    SetEvent(g_gate); waitwork(w2, TRUE); OK2(g_cnt >= 3 && g_cnt <= 10, "after cancelling: %ld ran", g_cnt);
    closework(w2); closework(w); closepool(pool);
    /* the instance functions */
    if (p_setev) {
        g_cnt = 0; ResetEvent(g_ev); w = newwork((PVOID)cb_ev, NULL, NULL); post(w);
        OK1(WaitForSingleObject(g_ev, 10000) == WAIT_OBJECT_0 && g_cnt == 1, "event set when the callback has returned"); waitwork(w, FALSE); closework(w);
        InitializeCriticalSection(&g_cs2); g_mx = CreateMutexA(NULL, FALSE, NULL); g_sem = CreateSemaphoreA(NULL, 0, 10, NULL);
        w = newwork((PVOID)cb_clean, NULL, NULL); post(w); OK1(WaitForSingleObject(g_ev, 10000) == WAIT_OBJECT_0, "event of the clean-up");
        OK1(WaitForSingleObject(g_mx, 2000) == WAIT_OBJECT_0, "mutex released"); ReleaseMutex(g_mx);
        for (i = 0; i < 3; i++) OK2(WaitForSingleObject(g_sem, 2000) == WAIT_OBJECT_0, "semaphore count %d", i);
        OK1(WaitForSingleObject(g_sem, 0) == WAIT_TIMEOUT, "semaphore: 3 and no more");
        EnterCriticalSection(&g_cs2); LeaveCriticalSection(&g_cs2); waitwork(w, FALSE); closework(w);
        ResetEvent(g_gate); ResetEvent(g_ev); g_cnt = 0; w = newwork((PVOID)cb_dis, NULL, NULL); post(w); WaitForSingleObject(g_ev, 10000);
        t0 = GetTickCount(); waitwork(w, FALSE); OK3(GetTickCount() - t0 < 5000 && g_cnt == 0, "a disassociated callback is not waited for: %lu ms, %ld", GetTickCount() - t0, g_cnt);
        SetEvent(g_gate); closework(w); for (i = 0; g_cnt < 1 && i < 500; i++) Sleep(10);
        ResetEvent(g_gate); g_now = g_cnt = 0; g_res = -1; w = newwork((PVOID)cb_long, NULL, NULL); post(w); for (i = 0; g_now < 1 && i < 500; i++) Sleep(10);
        OK2(g_res == TRUE, "CallbackMayRunLong: %ld", g_res); SetEvent(g_gate); waitwork(w, FALSE); closework(w);
    }
}
static void t_group(void)
{
    P_NEW0 newgrp = (P_NEW0)t_fn("CreateThreadpoolCleanupGroup"); P_V1 closegrp = (P_V1)t_fn("CloseThreadpoolCleanupGroup"); P_CGM members = (P_CGM)t_fn("CloseThreadpoolCleanupGroupMembers");
    P_NEW1 newpool = (P_NEW1)t_fn("CreateThreadpool"); P_V1 closepool = (P_V1)t_fn("CloseThreadpool"); P_V2 maxt = (P_V2)t_fn("SetThreadpoolThreadMaximum");
    P_NEW3 newtimer = (P_NEW3)t_fn("CreateThreadpoolTimer"), newwait = (P_NEW3)t_fn("CreateThreadpoolWait"); P_SW setwait = (P_SW)t_fn("SetThreadpoolWait");
    PVOID g, pool, w; ENV e; int i;
    if (!newgrp || !closegrp || !members || !newpool || !maxt || !newtimer || !newwait || !newwork) return;
    g = newgrp(); OK1(g != NULL, "CreateThreadpoolCleanupGroup"); pool = newpool(NULL); maxt(pool, 2);
    memset(&e, 0, sizeof e); e.Version = 3; e.Pool = pool; e.Group = g; e.Cancel = (PVOID)cb_canc; e.Priority = 1; e.Size = sizeof e;
    g_cnt = g_canc = g_arg = 0; for (i = 0; i < 5; i++) { w = newwork((PVOID)cb_work, (PVOID)10, &e); post(w); post(w); }
    members(g, FALSE, NULL); OK3(g_cnt == 10 && g_canc == 0, "all ten ran before the group's members were closed: %ld, cancel callbacks %ld", g_cnt, g_canc);
    ResetEvent(g_gate); g_cnt = g_now = 0; for (i = 0; i < 4; i++) { w = newwork((PVOID)cb_gate, (PVOID)(ULONG_PTR)(i + 1), &e); post(w); post(w); post(w); }
    newtimer((PVOID)cb_work, (PVOID)9, &e); setwait(newwait((PVOID)cb_work, (PVOID)9, &e), g_ev, NULL);
    for (i = 0; g_now < 2 && i < 500; i++) Sleep(10);
    SetEvent(g_gate); members(g, TRUE, (PVOID)77); OK3(g_canc == 6, "cancel callback once for each object: %ld (%ld callbacks ran)", g_canc, g_cnt); OK2(g_arg >= 1, "with the object's context: %ld", g_arg);
    e.Priority = 7; SetLastError(0); OK1(newwork((PVOID)cb_work, NULL, &e) == NULL, "priority 7 must fail"); OK2(GetLastError() == ERROR_INVALID_PARAMETER, "error %lu", GetLastError());
    closegrp(g); closepool(pool);
}
static volatile LONG g_tk[64], g_ntk; static DWORD g_t0;
static void CALLBACK cb_timer(PVOID in, PVOID ctx, PVOID t) { LONG n = add(&g_ntk, 1); (void)in; (void)ctx; (void)t; if (n <= 64) g_tk[n - 1] = (LONG)(GetTickCount() - g_t0); }
static void rel(FILETIME *f, LONG ms) { LONGLONG v = -(LONGLONG)ms * 10000; f->dwLowDateTime = (DWORD)v; f->dwHighDateTime = (DWORD)(v >> 32); }
static void t_timer(void)
{
    P_NEW3 nt = (P_NEW3)t_fn("CreateThreadpoolTimer"); P_ST st = (P_ST)t_fn("SetThreadpoolTimer"); P_B1 is = (P_B1)t_fn("IsThreadpoolTimerSet"); P_V2 wt = (P_V2)t_fn("WaitForThreadpoolTimerCallbacks"); P_V1 cl = (P_V1)t_fn("CloseThreadpoolTimer");
    P_STX stx = (P_STX)t_fn("SetThreadpoolTimerEx"); PVOID t; FILETIME f; SYSTEMTIME s; int i;
    if (!nt || !st || !is || !wt || !cl) return;
    t = nt((PVOID)cb_timer, NULL, NULL); OK1(t != NULL, "CreateThreadpoolTimer"); OK1(!is(t), "a new timer is not set");
    g_ntk = 0; g_t0 = GetTickCount(); rel(&f, 200); st(t, &f, 0, 0); OK1(is(t), "set"); Sleep(700); wt(t, FALSE);
    OK3(g_ntk == 1 && g_tk[0] >= 170 && g_tk[0] < 650, "once after 200 ms: %ld times, after %ld ms", g_ntk, g_tk[0]); OK1(is(t), "still \"set\" after it ran");
    g_ntk = 0; g_t0 = GetTickCount(); rel(&f, 100); st(t, &f, 100, 0); Sleep(1050); st(t, NULL, 0, 0); wt(t, TRUE); i = (int)g_ntk; OK2(i >= 6 && i <= 11, "every 100 ms for a second: %d times", i);
    OK1(!is(t), "not set any more"); Sleep(300); OK2(g_ntk == i, "none after it was switched off: %ld", g_ntk - i);
    g_ntk = 0; f.dwLowDateTime = f.dwHighDateTime = 0; st(t, &f, 0, 0); Sleep(200); OK2(g_ntk == 1, "due time 0: at once, %ld", g_ntk);
    g_ntk = 0; g_t0 = GetTickCount(); GetSystemTime(&s); SystemTimeToFileTime(&s, &f);
    { ULONGLONG v = ((ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime) + 3000000; f.dwLowDateTime = (DWORD)v; f.dwHighDateTime = (DWORD)(v >> 32); }
    st(t, &f, 0, 0); Sleep(800); OK3(g_ntk == 1 && g_tk[0] >= 250, "a point in time: %ld times, after %ld ms", g_ntk, g_tk[0]);
    if (stx) { rel(&f, 5000); OK1(!stx(t, &f, 0, 0), "Ex: was not waiting"); OK1(stx(t, NULL, 0, 0), "Ex: was waiting, now is not"); OK1(!stx(t, NULL, 0, 0), "Ex: again"); }
    cl(t);
}
static volatile LONG g_wres[16], g_nw;
static void CALLBACK cb_wait(PVOID in, PVOID ctx, PVOID w, ULONG r) { LONG n = add(&g_nw, 1); (void)in; (void)ctx; (void)w; if (n <= 16) g_wres[n - 1] = (LONG)r; }
static void t_wait(void)
{
    P_NEW3 nw = (P_NEW3)t_fn("CreateThreadpoolWait"); P_SW sw = (P_SW)t_fn("SetThreadpoolWait"); P_V2 ww = (P_V2)t_fn("WaitForThreadpoolWaitCallbacks"); P_V1 cl = (P_V1)t_fn("CloseThreadpoolWait");
    PVOID w, many[100]; HANDLE ev = CreateEventA(NULL, FALSE, FALSE, NULL), evs[100]; FILETIME f; int i;
    if (!nw || !sw || !ww || !cl) return;
    w = nw((PVOID)cb_wait, NULL, NULL); OK1(w != NULL, "CreateThreadpoolWait"); g_nw = 0;
    sw(w, ev, NULL); Sleep(100); OK2(g_nw == 0, "nothing yet: %ld", g_nw); SetEvent(ev); Sleep(300); OK3(g_nw == 1 && g_wres[0] == WAIT_OBJECT_0, "signalled: %ld, result %ld", g_nw, g_wres[0]);
    SetEvent(ev); Sleep(200); OK2(g_nw == 1, "once only: %ld", g_nw); OK1(WaitForSingleObject(ev, 0) == WAIT_OBJECT_0, "the second signal was not taken");
    g_nw = 0; rel(&f, 150); sw(w, ev, &f); Sleep(600); OK3(g_nw == 1 && g_wres[0] == WAIT_TIMEOUT, "time-out: %ld, result %ld", g_nw, g_wres[0]);
    g_nw = 0; sw(w, ev, NULL); sw(w, NULL, NULL); SetEvent(ev); Sleep(200); OK2(g_nw == 0, "called off: %ld", g_nw); ResetEvent(ev); cl(w);
    g_nw = 0; for (i = 0; i < 100; i++) { evs[i] = CreateEventA(NULL, TRUE, FALSE, NULL); many[i] = nw((PVOID)cb_wait, NULL, NULL); if (many[i]) sw(many[i], evs[i], NULL); }
    for (i = 0; i < 100; i++) SetEvent(evs[i]);
    for (i = 0; g_nw < 100 && i < 1000; i++) Sleep(10);
    OK2(g_nw == 100, "a hundred waits: %ld", g_nw);
    for (i = 0; i < 100; i++) { if (many[i]) { ww(many[i], FALSE); cl(many[i]); } CloseHandle(evs[i]); }
    CloseHandle(ev);
}
static volatile LONG g_io, g_ioerr, g_iobytes; static LPOVERLAPPED g_ioov;
static void CALLBACK cb_io(PVOID in, PVOID ctx, PVOID ov, ULONG err, ULONG_PTR n, PVOID io) { (void)in; (void)ctx; (void)io; g_ioov = (LPOVERLAPPED)ov; g_ioerr = (LONG)err; g_iobytes = (LONG)n; add(&g_io, 1); }
static BOOL (WINAPI *p_read)(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
static BOOL (WINAPI *p_write)(HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED);
static HANDLE (WINAPI *p_pipe)(LPCSTR, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPSECURITY_ATTRIBUTES);
static HANDLE (WINAPI *p_open)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static BOOL (WINAPI *p_close)(HANDLE);
static FARPROC own(const char *n, FARPROC sys) { return t_dll ? t_fn(n) : sys; }
static void t_io(void)
{
    P_NEWIO ni = (P_NEWIO)t_fn("CreateThreadpoolIo"); P_V1 st = (P_V1)t_fn("StartThreadpoolIo"), ca = (P_V1)t_fn("CancelThreadpoolIo"), cl = (P_V1)t_fn("CloseThreadpoolIo"); P_V2 wt = (P_V2)t_fn("WaitForThreadpoolIoCallbacks");
    HANDLE srv, cli; OVERLAPPED ov; char b[64]; DWORD n; PVOID io; BOOL r; char nm[64];
    *(FARPROC *)&p_read = own("ReadFile", (FARPROC)ReadFile); *(FARPROC *)&p_write = own("WriteFile", (FARPROC)WriteFile); *(FARPROC *)&p_close = own("CloseHandle", (FARPROC)CloseHandle);
    /* (the pipes of Windows 9x are REXSHIM's) */
    *(FARPROC *)&p_pipe = GetVersion() & 0x80000000UL ? own("CreateNamedPipeA", (FARPROC)CreateNamedPipeA) : (FARPROC)CreateNamedPipeA;
    *(FARPROC *)&p_open = GetVersion() & 0x80000000UL ? own("CreateFileA", (FARPROC)CreateFileA) : (FARPROC)CreateFileA;
    if (!ni || !st || !ca || !cl || !wt || !p_read || !p_write || !p_pipe || !p_open || !p_close) return;
    SetLastError(0); OK1(ni(INVALID_HANDLE_VALUE, (PVOID)cb_io, NULL, NULL) == NULL, "no file: must fail");
    wsprintfA(nm, "\\\\.\\pipe\\rxt%lu", GetCurrentProcessId());
    srv = p_pipe(nm, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, 0, 1, 4096, 4096, 0, NULL); cli = p_open(nm, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (srv == INVALID_HANDLE_VALUE || cli == INVALID_HANDLE_VALUE) { t_say("no named pipe here (%lu): I/O objects not checked", GetLastError()); return; }
    io = ni(srv, (PVOID)cb_io, NULL, NULL); OK2(io != NULL, "CreateThreadpoolIo: %lu", GetLastError()); if (!io) return;
    memset(&ov, 0, sizeof ov); g_io = 0; st(io); r = p_read(srv, b, sizeof b, NULL, &ov); OK3(!r && GetLastError() == ERROR_IO_PENDING, "read: %d, %lu", r, GetLastError());
    Sleep(100); OK2(g_io == 0, "nothing came yet: %ld", g_io); p_write(cli, "hello", 5, &n, NULL); wt(io, FALSE);
    OK4(g_io == 1 && g_ioerr == 0 && g_iobytes == 5, "callback: %ld times, error %ld, %ld bytes", g_io, g_ioerr, g_iobytes); OK1(g_ioov == &ov && !memcmp(b, "hello", 5), "with its OVERLAPPED and the data");
    memset(&ov, 0, sizeof ov); st(io); r = p_write(srv, "abc", 3, NULL, &ov); wt(io, FALSE); OK3(g_io == 2 && g_iobytes == 3, "write: %ld callbacks, %ld bytes", g_io, g_iobytes);
    st(io); ca(io); wt(io, FALSE); OK2(g_io == 2, "started and cancelled: %ld", g_io);
    memset(&ov, 0, sizeof ov); st(io); r = p_read(srv, b, sizeof b, NULL, &ov); p_close(cli); wt(io, FALSE); OK3(g_io == 3 && g_ioerr == ERROR_BROKEN_PIPE, "the other end closes: %ld, error %ld", g_io, g_ioerr);
    cl(io); p_close(srv);
}
static volatile LONG g_rw, g_rwto; static HANDLE g_rwgate;
static void CALLBACK cb_rw(PVOID ctx, BOOLEAN to) { if (to) add(&g_rwto, 1); if (ctx) { SetEvent(g_ev); WaitForSingleObject(g_rwgate, 10000); } add(&g_rw, 1); }
static void t_regwait(void)
{
    P_RW rw = (P_RW)t_fn("RegisterWaitForSingleObject"); P_UW uw = (P_UW)t_fn("UnregisterWaitEx"); HANDLE ev = CreateEventA(NULL, FALSE, FALSE, NULL), w = NULL, done = CreateEventA(NULL, TRUE, FALSE, NULL); int i;
    if (!rw || !uw) return;
    g_rwgate = CreateEventA(NULL, TRUE, FALSE, NULL);
    g_rw = g_rwto = 0; OK1(rw(&w, ev, (PVOID)cb_rw, NULL, INFINITE, 0), "RegisterWait"); for (i = 0; i < 5; i++) { SetEvent(ev); Sleep(60); }
    OK3(g_rw == 5 && !g_rwto, "five signals: %ld callbacks, %ld time-outs", g_rw, g_rwto);
    OK2(uw(w, INVALID_HANDLE_VALUE), "UnregisterWaitEx: %lu", GetLastError()); SetEvent(ev); Sleep(100); OK2(g_rw == 5, "none afterwards: %ld", g_rw); ResetEvent(ev);
    g_rw = g_rwto = 0; rw(&w, ev, (PVOID)cb_rw, NULL, 100, 0); Sleep(560); uw(w, INVALID_HANDLE_VALUE); OK2(g_rwto >= 3 && g_rwto <= 6, "time-out every 100 ms: %ld", g_rwto);
    g_rw = 0; rw(&w, ev, (PVOID)cb_rw, NULL, INFINITE, 8); SetEvent(ev); Sleep(100); SetEvent(ev); Sleep(100); OK2(g_rw == 1, "for once only: %ld", g_rw); uw(w, NULL); ResetEvent(ev);
    ResetEvent(g_ev); g_rw = 0; rw(&w, ev, (PVOID)cb_rw, (PVOID)1, INFINITE, 8); SetEvent(ev); WaitForSingleObject(g_ev, 5000); SetLastError(0);
    OK1(!uw(w, done), "while the callback runs: not over yet"); OK2(GetLastError() == ERROR_IO_PENDING, "error %lu", GetLastError()); OK1(WaitForSingleObject(done, 100) == WAIT_TIMEOUT, "event not set yet");
    SetEvent(g_rwgate); OK1(WaitForSingleObject(done, 5000) == WAIT_OBJECT_0 && g_rw == 1, "event set when it is over");
    SetLastError(0); OK1(!rw(&w, (HANDLE)(ULONG_PTR)0xDEAD0, (PVOID)cb_rw, NULL, 0, 0), "no handle: must fail");
}
static void t_time(void)
{
    typedef void (WINAPI *PV)(PULONGLONG); typedef BOOL (WINAPI *PB)(PULONGLONG); PV a = (PV)t_fn("QueryInterruptTime"), b = (PV)t_fn("QueryInterruptTimePrecise"), d = (PV)t_fn("QueryUnbiasedInterruptTimePrecise"); PB c = (PB)t_fn("QueryUnbiasedInterruptTime");
    ULONGLONG x, y, z, u; int i, back = 0;
    if (!a || !b || !c || !d) return;
    a(&x); Sleep(300); a(&y); OK2((LONG)(y - x) > 2500000 && (LONG)(y - x) < 9000000, "300 ms are %ld", (LONG)(y - x));
    b(&z); a(&y); OK2((LONG)(z - y) > -1000000 && (LONG)(z - y) < 1000000, "precise and coarse: %ld apart", (LONG)(z - y));
    for (i = 0; i < 1000; i++) { b(&u); if (u < z) back++; z = u; }
    OK2(!back, "precise went back %d times", back);
    OK1(c(&u), "QueryUnbiasedInterruptTime"); d(&z); OK2((LONG)(z - u) > -1000000 && (LONG)(z - u) < 5000000, "unbiased: %ld apart", (LONG)(z - u)); SetLastError(0); OK1(!c(NULL), "NULL must fail");
}
static void t_same(void)
{
    typedef BOOL (WINAPI *P)(HANDLE, HANDLE); P f = (P)t_fn("CompareObjectHandles");
    HANDLE a = CreateEventA(NULL, FALSE, FALSE, NULL), b = NULL, c = CreateEventA(NULL, FALSE, FALSE, NULL), p = OpenProcess(PROCESS_ALL_ACCESS, FALSE, GetCurrentProcessId());
    if (!f) return;
    DuplicateHandle(GetCurrentProcess(), a, GetCurrentProcess(), &b, 0, FALSE, DUPLICATE_SAME_ACCESS);
    OK1(f(a, a), "a handle and itself"); OK1(f(a, b), "a copy"); OK1(!f(a, c), "another event"); OK1(f(p, GetCurrentProcess()), "this process"); CloseHandle(a); CloseHandle(b); CloseHandle(c); CloseHandle(p);
}
int main(int argc, char **argv)
{
    int r = t_begin(argc, argv); if (r) return r;
    InitializeCriticalSection(&g_cs);
    t_say("addresses"); t_addr(); t_say("barriers"); t_barrier(); t_say("work"); t_work(); t_say("groups"); t_group(); t_say("timers"); t_timer(); t_say("waits"); t_wait(); t_say("I/O"); t_io();
    t_say("registered waits"); t_regwait(); t_say("times"); t_time(); t_say("same objects"); t_same();
    return t_end("TPTEST");
}
