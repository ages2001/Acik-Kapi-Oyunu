/*
 * wrtcore.c - RetroExtender's Windows Runtime: the application, its window, its messages
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * CoreApplication.Run makes a thread for the view, as Windows does (main() is
 * in the multithreaded apartment, the view has its own), and goes through the
 * steps of IFrameworkView: Initialize, SetWindow, Load, the event Activated,
 * Run, Uninitialize.  The CoreWindow is an ordinary window here; its messages
 * become the events the program added handlers for.
 *
 * One unit is one pixel (96 dots per inch) on these systems.
 */
#include "wrt.h"
#include "wrtcore.h"
#include "wrtxaml.h"
#include "../common/rexlegacy.h"
#ifndef WM_MOUSEWHEEL
#define WM_MOUSEWHEEL 0x20A
#endif
#define WM_TASKS (WM_USER + 90)

/* ---- the threads that have a dispatcher -------------------------------------------- */
typedef struct TASK { struct TASK *next; IUnknown *h; WO *op; int prio, idle; } TASK;       /* op: what RunAsync gave back */
static CVIEW *g_views; static DWORD g_tls = 0xFFFFFFFFUL; static WO *g_main;
static CRITICAL_SECTION g_tcs; static LONG g_tci;
CVIEW *wc_view(void) { return g_tls == 0xFFFFFFFFUL ? NULL : (CVIEW *)TlsGetValue(g_tls); }
CVIEW *wc_main(void) { return g_main ? (CVIEW *)g_main->d : NULL; }
static HRESULT WINAPI wc_none(void) { return wrt_error(0x80070490L, "This thread has no CoreWindow."); }        /* ELEMENT_NOT_FOUND */

static void run_task(TASK *t)
{
    HRESULT hr;
    if (t->idle) { WO *a = wo_make(NULL, wm_iface("Windows.UI.Core.IIdleDispatchedHandlerArgs")); BYTE y = 1; if (a) wrt_put(a, "IsDispatcherIdle", 'b', &y, 1); hr = ((HRESULT (WINAPI *)(void *, void *))VT(t->h)[3])(t->h, a ? wo_def(a) : NULL); if (a) wo_rel(a); }
    else hr = ((HRESULT (WINAPI *)(void *))VT(t->h)[3])(t->h);
    if (t->op) { BYTE y = 1; wa_done(t->op, hr, &y); wo_rel(t->op); }
    RELEASE(t->h); wrt_free(t);
}
static TASK *next_task(CVIEW *v, int low)                    /* the first of the highest priority; low: also those for when there is nothing else to do */
{
    TASK **pp, **b = NULL, *t = NULL;
    rexl_cs_once(&g_tci, &g_tcs); EnterCriticalSection(&g_tcs);
    for (pp = (TASK **)&v->tasks; *pp; pp = &(*pp)->next) if ((low || (*pp)->prio >= 0) && (!b || (*pp)->prio > (*b)->prio)) b = pp;
    if (b) { t = *b; *b = t->next; }
    LeaveCriticalSection(&g_tcs);
    return t;
}
static HRESULT post(CVIEW *v, int prio, IUnknown *h, int idle, WO *op)
{
    TASK *t, **pp;
    if (!h) return E_INVALIDARG;
    if ((t = (TASK *)wrt_alloc(sizeof *t)) == NULL) return E_OUTOFMEMORY;
    while (v->prime) v = v->prime; ADDREF(h); t->h = h; t->prio = prio; t->idle = idle; t->op = op; if (op) wo_ref(op);
    rexl_cs_once(&g_tci, &g_tcs); EnterCriticalSection(&g_tcs);
    for (pp = (TASK **)&v->tasks; *pp; pp = &(*pp)->next) ;
    *pp = t; LeaveCriticalSection(&g_tcs);
    PostMessageA(v->hq, WM_TASKS, 0, 0);
    return S_OK;
}
int wc_post(CVIEW *v, int prio, void *handler) { return SUCCEEDED(post(v, prio, (IUnknown *)handler, 0, NULL)); }

/* ---- CoreDispatcher -------------------------------------------------------------------- */
#define DV ((CVIEW *)t->o->d)
static HRESULT WINAPI cd_access(WF *t, BYTE *out) { if (!out) return E_POINTER; *out = (BYTE)(DV->tid == GetCurrentThreadId()); return S_OK; }
static HRESULT run_async(WF *t, int prio, IUnknown *h, int idle, const char *res, void **out)
{
    WO *op; HRESULT hr;
    if (!out) return E_POINTER;
    *out = NULL; if ((op = wa_op(res)) == NULL) return E_OUTOFMEMORY;
    if (FAILED(hr = post(DV, prio, h, idle, op))) { wo_rel(op); return hr; }
    return wo_out(op, out);
}
static HRESULT WINAPI cd_run(WF *t, int prio, IUnknown *h, void **out) { return run_async(t, prio, h, 0, NULL, out); }
static HRESULT WINAPI cd_idle(WF *t, IUnknown *h, void **out) { return run_async(t, -2, h, 1, NULL, out); }
static HRESULT WINAPI cd_try(WF *t, int prio, IUnknown *h, void **out) { return run_async(t, prio, h, 0, "Boolean", out); }
static HRESULT WINAPI cd_tryidle(WF *t, IUnknown *h, void **out) { return run_async(t, -2, h, 1, "Boolean", out); }
static int one(CVIEW *v, int wait)                           /* one message or task; 0: there was none */
{
    MSG m; TASK *k;
    if ((k = next_task(v, 0)) != NULL) { run_task(k); return 1; }
    if (!PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
        if ((k = next_task(v, 1)) != NULL) { run_task(k); return 1; }
        if (!wait) return 0;
        if (GetMessageA(&m, NULL, 0, 0) <= 0) { v->quit = 1; return 1; }
    }
    if (m.message == WM_QUIT) { v->quit = 1; return 1; }
    if (m.message == WM_TASKS) return 1;                     /* (the tasks are looked at first, above) */
    TranslateMessage(&m); DispatchMessageA(&m);
    return 1;
}
void wc_loop(CVIEW *v) { while (!v->quit && !v->closed) one(v, 1); }
static HRESULT WINAPI cd_events(WF *t, int how)
{
    CVIEW *v = DV;
    if (v->tid != GetCurrentThreadId()) return 0x8001010EL;  /* RPC_E_WRONG_THREAD */
    switch (how) {
    case 0: one(v, 1); while (!v->quit && one(v, 0)) ; break;         /* one, and what is there besides */
    case 1: one(v, 0); break;
    case 2: v->stop = 0; while (!v->quit && !v->stop && !v->closed) one(v, 1); break;
    case 3: while (!v->quit && one(v, 0)) ; break;
    default: return E_INVALIDARG;
    }
    return S_OK;
}
static HRESULT WINAPI cd_stop(WF *t) { DV->stop = 1; PostMessageA(DV->hq, WM_TASKS, 0, 0); return S_OK; }
static HRESULT WINAPI cd_prio(WF *t, int *out) { if (!out) return E_POINTER; *out = wrt_get_i(t->o, "CurrentPriority", 0); return S_OK; }
static HRESULT WINAPI cd_yield(WF *t, BYTE *out) { MSG m; if (!out) return E_POINTER; *out = (BYTE)(PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE) || DV->tasks); return S_OK; }
static HRESULT WINAPI cd_yieldp(WF *t, int p, BYTE *out) { (void)p; return cd_yield(t, out); }
static const WM M_CD[] = { { "get_HasThreadAccess", (void *)cd_access }, { "ProcessEvents", (void *)cd_events }, { "RunAsync", (void *)cd_run }, { "RunIdleAsync", (void *)cd_idle }, { NULL, NULL } };
static const WM M_CD2[] = { { "TryRunAsync", (void *)cd_try }, { "TryRunIdleAsync", (void *)cd_tryidle }, { NULL, NULL } };
static const WM M_CDP[] = { { "get_CurrentPriority", (void *)cd_prio }, { "ShouldYield#8", (void *)cd_yield }, { "ShouldYield#9", (void *)cd_yieldp }, { "StopProcessEvents", (void *)cd_stop }, { NULL, NULL } };

/* ---- CoreWindow: what messages become -------------------------------------------------------- */
typedef struct { DWORD repeat, scan; BYTE ext, menu, was, up; } KST;                   /* CorePhysicalKeyStatus */
static WO *args(const char *cls) { WO *o = wo_new(cls); if (o) o->bag = 1; return o; }
static void put_b(WO *o, const char *k, int v) { BYTE b = (BYTE)(v != 0); wrt_put(o, k, 'b', &b, 1); }
static KST keyst(LPARAM l) { KST k; k.repeat = LOWORD(l); k.scan = HIWORD(l) & 0xFF; k.ext = (BYTE)(l >> 24 & 1); k.menu = (BYTE)(l >> 29 & 1); k.was = (BYTE)(l >> 30 & 1); k.up = (BYTE)((DWORD)l >> 31); return k; }
static int fire(CVIEW *v, const char *ev, WO *a)             /* 1: a handler has set Handled */
{ int h; if (!a) return 0; wrt_fire(v->win, ev, wo_def(v->win), wo_def(a)); if (v->xwin) wrt_fire(v->xwin, ev, wo_def(v->xwin), wo_def(a));       /* (XAML's Window has some of the same) */
  h = wrt_get_i(a, "Handled", 0); wo_rel(a); return h; }
static int mods(void) { return (GetKeyState(VK_CONTROL) < 0 ? 1 : 0) | (GetKeyState(VK_MENU) < 0 ? 2 : 0) | (GetKeyState(VK_SHIFT) < 0 ? 4 : 0); }          /* VirtualKeyModifiers */
static WO *g_mouse;
static WO *mouse(void)
{
    WO *o;
    if (g_mouse) return g_mouse;
    if ((o = args("Windows.Devices.Input.PointerDevice")) != NULL) {
        FRECT r; r.x = r.y = 0; r.w = (float)GetSystemMetrics(SM_CXSCREEN); r.h = (float)GetSystemMetrics(SM_CYSCREEN);
        wrt_put_i(o, "PointerDeviceType", 2); wrt_put_i(o, "MaxContacts", 1); wrt_put(o, "PhysicalDeviceRect", 'v', &r, 16); wrt_put(o, "ScreenRect", 'v', &r, 16); put_b(o, "IsIntegrated", 0); wrt_put_own(o, "SupportedUsages", wv_view("Windows.Devices.Input.PointerDeviceUsage"));
    }
    return g_mouse = o;
}
static DWORD g_frame;
/* a point where the mouse is: kind is a PointerUpdateKind */
WO *wc_point(int x, int y, WPARAM keys, int wheel, int horz, int kind)
{
    WO *p = args("Windows.UI.Input.PointerPoint"), *q = args("Windows.UI.Input.PointerPointProperties"); FPOINT f; FRECT r; LONGLONG tm = (LONGLONG)GetTickCount() * 1000;
    if (!p || !q) return NULL;
    f.x = (float)x; f.y = (float)y; r.x = f.x; r.y = f.y; r.w = r.h = 0;
    wrt_put_o(p, "PointerDevice", mouse() ? wo_def(mouse()) : NULL); wrt_put(p, "Position", 'v', &f, 8); wrt_put(p, "RawPosition", 'v', &f, 8); wrt_put_i(p, "PointerId", 1); wrt_put_i(p, "FrameId", (int)++g_frame); wrt_put(p, "Timestamp", 'l', &tm, 8);
    put_b(p, "IsInContact", (keys & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON)) != 0);
    put_b(q, "IsLeftButtonPressed", keys & MK_LBUTTON); put_b(q, "IsRightButtonPressed", keys & MK_RBUTTON); put_b(q, "IsMiddleButtonPressed", keys & MK_MBUTTON); wrt_put_i(q, "MouseWheelDelta", wheel); put_b(q, "IsHorizontalMouseWheel", horz);
    put_b(q, "IsPrimary", 1); put_b(q, "IsInRange", 1); put_b(q, "TouchConfidence", 1); wrt_put_f(q, "Pressure", 0.5f); wrt_put(q, "ContactRect", 'v', &r, 16); wrt_put(q, "ContactRectRaw", 'v', &r, 16); wrt_put_i(q, "PointerUpdateKind", kind);
    wrt_put_own(p, "Properties", q);
    return p;
}
static HRESULT WINAPI pe_inter(WF *t, void **out)            /* PointerEventArgs.GetIntermediatePoints: there is only the one */
{
    WO *v = wv_new("Windows.UI.Input.PointerPoint"); void *p = wrt_get_o(t->o, "CurrentPoint");
    if (!out) return E_POINTER;
    *out = NULL; if (!v) return E_OUTOFMEMORY;
    if (p) wv_add(v, &p);
    return wo_out(v, out);
}
static HRESULT WINAPI ppp_usage(WF *t, DWORD a, DWORD b, BYTE *out) { (void)t; (void)a; (void)b; if (!out) return E_POINTER; *out = 0; return S_OK; }
static const WM M_PE[] = { { "GetIntermediatePoints", (void *)pe_inter }, { NULL, NULL } };
static const WM M_PPP[] = { { "HasUsage", (void *)ppp_usage }, { NULL, NULL } };
static void pointer(CVIEW *v, const char *ev, int x, int y, WPARAM keys, int wheel, int horz, int kind)
{
    WO *a = args("Windows.UI.Core.PointerEventArgs");
    v->px = x; v->py = y; v->keys = keys;
    if (!a) return;
    wrt_put_own(a, "CurrentPoint", wc_point(x, y, keys, wheel, horz, kind)); wrt_put_i(a, "KeyModifiers", mods());
    if (v->input && v->input(v, ev, a)) { wo_rel(a); return; }           /* (XAML has it) */
    fire(v, ev, a);
}
static void size_of(CVIEW *v, FSIZE *s) { RECT r; GetClientRect(v->h, &r); s->w = (float)r.right; s->h = (float)r.bottom; }
void wc_visible(CVIEW *v, int on)
{
    WO *a;
    if (v->visible == on) return;
    v->visible = on; if ((a = args("Windows.UI.Core.VisibilityChangedEventArgs")) != NULL) { put_b(a, "Visible", on); fire(v, "VisibilityChanged", a); }
}
static int accel(CVIEW *v, UINT m, WPARAM w, LPARAM l)       /* CoreDispatcher.AcceleratorKeyActivated sees every key first */
{
    WO *a; KST k; int r;
    if (!wrt_has(v->disp, "AcceleratorKeyActivated") || (a = args("Windows.UI.Core.AcceleratorKeyEventArgs")) == NULL) return 0;
    k = keyst(l); wrt_put_i(a, "EventType", m == WM_KEYDOWN ? 0 : m == WM_KEYUP ? 1 : m == WM_CHAR ? 2 : m == WM_DEADCHAR ? 3 : m == WM_SYSKEYDOWN ? 4 : m == WM_SYSKEYUP ? 5 : 6);
    wrt_put_i(a, "VirtualKey", (int)w); wrt_put(a, "KeyStatus", 'v', &k, sizeof k);
    wrt_fire(v->disp, "AcceleratorKeyActivated", wo_def(v->disp), wo_def(a)); r = wrt_get_i(a, "Handled", 0); wo_rel(a);
    return r;
}
static HANDLE g_susp;                                        /* the program holds the end up (SuspendingOperation.GetDeferral) */
static LONG g_defer;
static HRESULT WINAPI sd_done(WF *t) { if (!wrt_get_i(t->o, "Done", 0)) { wrt_put_i(t->o, "Done", 1); if (rexl_add(&g_defer, -1) == 0 && g_susp) SetEvent(g_susp); } return S_OK; }
static HRESULT WINAPI so_defer(WF *t, void **out) { WO *o; (void)t; if (!out) return E_POINTER; *out = NULL; if ((o = wo_new("Windows.ApplicationModel.SuspendingDeferral")) == NULL) return E_OUTOFMEMORY; rexl_add(&g_defer, 1); if (g_susp) ResetEvent(g_susp); return wo_out(o, out); }
static const WM M_SO[] = { { "GetDeferral", (void *)so_defer }, { NULL, NULL } };
static const WM M_SD[] = { { "Complete", (void *)sd_done }, { NULL, NULL } };
static void suspend(CVIEW *v)                                /* a program is told before it is ended: it saves what it wants to keep, five seconds at most */
{
    WO *a, *o, *app = wo_static("Windows.ApplicationModel.Core.CoreApplication"); FILETIME ft; LONGLONG d; DWORD t0;
    if (!app) return;
    if (!g_susp) g_susp = CreateEventA(NULL, TRUE, TRUE, NULL);
    a = args("Windows.ApplicationModel.SuspendingEventArgs"); o = args("Windows.ApplicationModel.SuspendingOperation"); if (!a || !o) return;
    { SYSTEMTIME st; GetSystemTime(&st); SystemTimeToFileTime(&st, &ft); } d = ((LONGLONG)ft.dwHighDateTime << 32 | ft.dwLowDateTime) + 50000000; wrt_put(o, "Deadline", 'v', &d, 8); wrt_put_own(a, "SuspendingOperation", o);
    if (v->suspending) v->suspending(v, a);
    wrt_fire(app, "Suspending", NULL, wo_def(a)); wo_rel(a);
    for (t0 = GetTickCount(); g_defer > 0 && GetTickCount() - t0 < 5000; ) { if (MsgWaitForMultipleObjects(1, &g_susp, FALSE, 200, QS_ALLINPUT) != WAIT_OBJECT_0) while (one(v, 0)) ; else break; }
}

/* a swap chain of Direct3D 11 (REXDX.DLL, src/dx/dxgi.c) leaves this in the window's property "REX.Present": it paints its last picture again */
typedef struct { DWORD size; void (__cdecl *paint)(void *ctx); void *ctx; } HOOKP;
static UINT g_first;                                         /* its message that the first picture is there */
static int under(HWND h, POINT p) { ClientToScreen(h, &p); return WindowFromPoint(p) == h; }
static void size_keep(CVIEW *v);
static LRESULT message(CVIEW *v, HWND h, UINT m, WPARAM w, LPARAM l);
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    CVIEW *was = wc_view(), *v = was; LRESULT r; if (v && v->h == h) return message(v, h, m, w, l);
    for (v = g_views; v && v->h != h; v = v->next) ; if (!v || v->tid != GetCurrentThreadId() || v->closed) return DefWindowProcA(h, m, w, l);
    TlsSetValue(g_tls, v); r = message(v, h, m, w, l); TlsSetValue(g_tls, was); return r;               /* one of several in this thread: it is the one that is asked for now */
}
static LRESULT message(CVIEW *v, HWND h, UINT m, WPARAM w, LPARAM l)
{
    WO *a; KST k; FSIZE s;
    if (m == g_first && m) { wc_drawn(v); return 0; }
    if (v->hook) { LRESULT r = 0; if (v->hook(v, m, w, l, &r)) return r; }
    switch (m) {
    case WM_ACTIVATE:
        if ((a = args("Windows.UI.Core.WindowActivatedEventArgs")) != NULL) { wrt_put_i(a, "WindowActivationState", LOWORD(w) == WA_INACTIVE ? 1 : LOWORD(w) == WA_CLICKACTIVE ? 2 : 0); fire(v, "Activated", a); }
        break;
    case WM_SIZE:
        if (w == SIZE_MINIMIZED) { wc_visible(v, 0); return 0; }
        if (!v->shown) return 0;
        wc_visible(v, 1); size_of(v, &s);
        if (s.w != v->w || s.h != v->hh) {
            v->w = s.w; v->hh = s.h;
            if (v->sized) v->sized(v);
            if ((a = args("Windows.UI.Core.WindowSizeChangedEventArgs")) != NULL) { wrt_put(a, "Size", 'v', &s, 8); fire(v, "SizeChanged", a); }
            wd_changed(v);
        }
        return 0;
    case WM_GETMINMAXINFO: { MINMAXINFO *i = (MINMAXINFO *)l; RECT r; if (v->full || v->prime) break; r.left = r.top = 0; r.right = v->over ? 150 : v->minw; r.bottom = v->over ? 150 : v->minh; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE); i->ptMinTrackSize.x = r.right - r.left; i->ptMinTrackSize.y = r.bottom - r.top; return 0; }
    case WM_ERASEBKGND: { RECT r; HBRUSH b; if (v->drawn) return 1; GetClientRect(h, &r); b = CreateSolidBrush(v->back); FillRect((HDC)w, &r, b); DeleteObject(b); return 1; }
    case WM_PAINT: { PAINTSTRUCT p; HDC dc = BeginPaint(h, &p); HOOKP *k = (HOOKP *)GetPropA(h, "REX.Present"); if (v->paint) v->paint(v, dc, &p.rcPaint); else if (!v->drawn) wd_splash(v, dc); EndPaint(h, &p); if (!v->paint && k && v->drawn) k->paint(k->ctx); return 0; }
    case WM_KEYDOWN: case WM_KEYUP: case WM_SYSKEYDOWN: case WM_SYSKEYUP:
        if (accel(v, m, w, l)) return 0;
        if ((a = args("Windows.UI.Core.KeyEventArgs")) != NULL) {
            const char *ev = m == WM_KEYDOWN || m == WM_SYSKEYDOWN ? "KeyDown" : "KeyUp";
            k = keyst(l); wrt_put_i(a, "VirtualKey", (int)w); wrt_put(a, "KeyStatus", 'v', &k, sizeof k);
            if (v->input && v->input(v, ev, a)) { wo_rel(a); return 0; }
            fire(v, ev, a);
        }
        if (m == WM_SYSKEYDOWN || m == WM_SYSKEYUP) break;   /* Alt+F4 and the window's menu */
        return 0;
    case WM_CHAR: case WM_SYSCHAR:
        if (accel(v, m, w, l)) return 0;
        if (m == WM_SYSCHAR) break;
        if ((a = args("Windows.UI.Core.CharacterReceivedEventArgs")) != NULL) {
            char c = (char)w; WCHAR u = (WCHAR)w; if (w > 0x7F) MultiByteToWideChar(CP_ACP, 0, &c, 1, &u, 1);
            k = keyst(l); wrt_put_i(a, "KeyCode", u); wrt_put(a, "KeyStatus", 'v', &k, sizeof k);
            if (v->input && v->input(v, "CharacterReceived", a)) { wo_rel(a); return 0; }
            fire(v, "CharacterReceived", a);
        }
        return 0;
    case WM_MOUSEMOVE:
        if (v->px == (short)LOWORD(l) && v->py == (short)HIWORD(l) && v->keys == w && v->inside) return 0;
        if (!v->inside) { v->inside = 1; pointer(v, "PointerEntered", (short)LOWORD(l), (short)HIWORD(l), w, 0, 0, 0); SetTimer(h, 77, 100, NULL); }
        pointer(v, "PointerMoved", (short)LOWORD(l), (short)HIWORD(l), w, 0, 0, 0);
        return 0;
    case WM_TIMER:                                           /* (WM_MOUSELEAVE is there from Windows 98 and NT 4.0 on) */
        if (w == 77) { POINT p; RECT r; GetCursorPos(&p); ScreenToClient(h, &p); GetClientRect(h, &r); if (GetCapture() == h || (PtInRect(&r, p) && under(h, p)) || (v->prime && isle_over((XW *)v->xw))) return 0; KillTimer(h, 77); v->inside = 0; pointer(v, "PointerExited", p.x, p.y, 0, 0, 0, 0); return 0; }
        break;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: if (v->prime && GetFocus() != h) SetFocus(h); SetCapture(h); pointer(v, "PointerPressed", (short)LOWORD(l), (short)HIWORD(l), w | MK_LBUTTON, 0, 0, 1); return 0;
    case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK: SetCapture(h); pointer(v, "PointerPressed", (short)LOWORD(l), (short)HIWORD(l), w | MK_RBUTTON, 0, 0, 3); return 0;
    case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK: SetCapture(h); pointer(v, "PointerPressed", (short)LOWORD(l), (short)HIWORD(l), w | MK_MBUTTON, 0, 0, 5); return 0;
    case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP:
        pointer(v, "PointerReleased", (short)LOWORD(l), (short)HIWORD(l), w, 0, 0, m == WM_LBUTTONUP ? 2 : m == WM_RBUTTONUP ? 4 : 6);
        if (!(w & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON)) && GetCapture() == h) ReleaseCapture();          /* (after it: WM_CAPTURECHANGED would take the button away) */
        return 0;
    case WM_MOUSEWHEEL: { POINT p; p.x = (short)LOWORD(l); p.y = (short)HIWORD(l); ScreenToClient(h, &p); pointer(v, "PointerWheelChanged", p.x, p.y, LOWORD(w), (short)HIWORD(w), 0, 0); return 0; }
    case WM_CAPTURECHANGED: if ((HWND)l != h && v->keys & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON)) pointer(v, "PointerCaptureLost", v->px, v->py, 0, 0, 0, 0); return 0;
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { SetCursor(v->nocur ? NULL : v->cur ? v->cur : LoadCursor(NULL, IDC_ARROW)); return TRUE; } break;
    case WM_CLOSE:
        if (v->closed) return 0;
        size_keep(v);
        wc_visible(v, 0); suspend(v);
        if ((a = args("Windows.UI.Core.CoreWindowEventArgs")) != NULL) fire(v, "Closed", a);
        ShowWindow(h, SW_HIDE); wrt_log("the window is closed: the program ends");
        ExitProcess(0);                                      /* as Windows does it: a packaged program is ended, it does not end itself */
        return 0;
    case WM_ENDSESSION: if (w) suspend(v); return 0;
    case WM_DESTROY: v->closed = 1; return 0;
    }
    return DefWindowProcA(h, m, w, l);
}
static LRESULT CALLBACK qproc(HWND h, UINT m, WPARAM w, LPARAM l)       /* the window tasks are announced to: it also works while a message box or a menu has its own loop */
{
    CVIEW *v = wc_view(); TASK *t;
    if (v && m == WM_TASKS) { while ((t = next_task(v, 1)) != NULL) run_task(t); return 0; }
    return DefWindowProcA(h, m, w, l);
}

/* ---- CoreWindow: its methods -------------------------------------------------------------------- */
static HRESULT WINAPI cw_bounds(WF *t, FRECT *r) { POINT p; RECT c; if (!r) return E_POINTER; p.x = p.y = 0; ClientToScreen(DV->h, &p); GetClientRect(DV->h, &c); r->x = (float)p.x; r->y = (float)p.y; r->w = (float)c.right; r->h = (float)c.bottom; if (IsIconic(DV->h)) { r->w = DV->w; r->h = DV->hh; } return S_OK; }
static HRESULT WINAPI cw_disp(WF *t, void **out) { if (!out) return E_POINTER; return wo_give(DV->disp, out); }
static HRESULT WINAPI cw_props(WF *t, void **out) { if (!out) return E_POINTER; if (!wrt_prop(t->o, "*props")) wrt_put_own(t->o, "*props", wo_new("Windows.Foundation.Collections.PropertySet")); if ((*out = wrt_get_o(t->o, "*props")) == NULL) return E_OUTOFMEMORY; ADDREF(*out); return S_OK; }
static HRESULT WINAPI cw_pos(WF *t, FPOINT *out) { POINT p; if (!out) return E_POINTER; GetCursorPos(&p); out->x = (float)p.x; out->y = (float)p.y; (void)t; return S_OK; }
static HRESULT WINAPI cw_setpos(WF *t, FPOINT p) { (void)t; SetCursorPos((int)p.x, (int)p.y); return S_OK; }
static HRESULT WINAPI cw_visible(WF *t, BYTE *out) { if (!out) return E_POINTER; *out = (BYTE)(DV->visible != 0); return S_OK; }
static HRESULT WINAPI cw_activate(WF *t) { wc_show(DV); return S_OK; }
static HRESULT WINAPI cw_close(WF *t) { PostMessageA(DV->h, WM_CLOSE, 0, 0); return S_OK; }
static HRESULT WINAPI cw_key(WF *t, int k, int *out) { SHORT s; (void)t; if (!out) return E_POINTER; s = GetKeyState(k); *out = (s < 0 ? 1 : 0) | (s & 1 ? 2 : 0); return S_OK; }
static HRESULT WINAPI cw_akey(WF *t, int k, int *out) { (void)t; if (!out) return E_POINTER; *out = GetAsyncKeyState(k) < 0 ? 1 : 0; return S_OK; }
static HRESULT WINAPI cw_capt(WF *t) { SetCapture(DV->h); return S_OK; }
static HRESULT WINAPI cw_rel(WF *t) { if (GetCapture() == DV->h) ReleaseCapture(); return S_OK; }
static HRESULT WINAPI cw_input(WF *t, BYTE *out) { if (!out) return E_POINTER; *out = (BYTE)(IsWindowEnabled(DV->h) != 0); return S_OK; }
static HRESULT WINAPI cw_setinput(WF *t, BYTE on) { EnableWindow(DV->h, on); return S_OK; }
static HRESULT WINAPI cw_cursor(WF *t, void **out) { if (!out) return E_POINTER; if ((*out = wrt_get_o(t->o, "PointerCursor")) != NULL) ADDREF(*out); return S_OK; }
static HRESULT WINAPI cw_setcursor(WF *t, void *c)           /* NULL hides it */
{
    static const LPCSTR id[] = { IDC_ARROW, IDC_CROSS, NULL, IDC_ARROW, IDC_ARROW, IDC_IBEAM, MAKEINTRESOURCE(32646), MAKEINTRESOURCE(32643), MAKEINTRESOURCE(32645), MAKEINTRESOURCE(32642), MAKEINTRESOURCE(32644), MAKEINTRESOURCE(32648), IDC_UPARROW, IDC_WAIT };
    CVIEW *v = DV; POINT p; int k; WO *o = wo_of(c);
    wrt_put_o(t->o, "PointerCursor", c); v->nocur = c == NULL; v->cur = NULL;
    if (o) { k = wrt_get_i(o, "Type", 0); if (k == 3) k = 0; if (k >= 0 && k < 14 && id[k]) v->cur = LoadCursorA(NULL, id[k]); if (!v->cur && k != 2) v->cur = LoadCursorA(NULL, IDC_ARROW); }
    GetCursorPos(&p); if (WindowFromPoint(p) == v->h) SetCursor(v->nocur ? NULL : v->cur ? v->cur : LoadCursor(NULL, IDC_ARROW));
    return S_OK;
}
static HRESULT WINAPI cc_make(WF *t, int type, DWORD id, void **out) { WO *o; (void)t; if (!out) return E_POINTER; *out = NULL; if ((o = wo_new("Windows.UI.Core.CoreCursor")) == NULL) return E_OUTOFMEMORY; wrt_put_i(o, "Type", type); wrt_put_i(o, "Id", (int)id); return wo_out(o, out); }
static HRESULT WINAPI cw_get(WF *t, void **out) { CVIEW *v = wc_view(); (void)t; if (!out) return E_POINTER; *out = NULL; return v && v->win ? wo_give(v->win, out) : S_OK; }       /* (NULL and no error on another thread) */
static HRESULT WINAPI cw_flow(WF *t, int *out) { if (!out) return E_POINTER; *out = wrt_get_i(t->o, "FlowDirection", 0); return S_OK; }
static HRESULT WINAPI cw_setflow(WF *t, int f) { wrt_put_i(t->o, "FlowDirection", f); return S_OK; }
static HRESULT WINAPI cw_mode(WF *t, int *out) { if (!out) return E_POINTER; *out = GetActiveWindow() == DV->h ? 3 : DV->shown ? 2 : 1; return S_OK; }     /* CoreWindowActivationMode */
static const WM M_CW[] = { { "get_Bounds", (void *)cw_bounds }, { "get_CustomProperties", (void *)cw_props }, { "get_Dispatcher", (void *)cw_disp }, { "get_FlowDirection", (void *)cw_flow }, { "put_FlowDirection", (void *)cw_setflow }, { "get_IsInputEnabled", (void *)cw_input }, { "put_IsInputEnabled", (void *)cw_setinput },
    { "get_PointerCursor", (void *)cw_cursor }, { "put_PointerCursor", (void *)cw_setcursor }, { "get_PointerPosition", (void *)cw_pos }, { "get_Visible", (void *)cw_visible }, { "Activate", (void *)cw_activate }, { "Close", (void *)cw_close }, { "GetAsyncKeyState", (void *)cw_akey }, { "GetKeyState", (void *)cw_key },
    { "ReleasePointerCapture", (void *)cw_rel }, { "SetPointerCapture", (void *)cw_capt }, { NULL, NULL } };
static const WM M_CW2[] = { { "put_PointerPosition", (void *)cw_setpos }, { NULL, NULL } };
static const WM M_CW5[] = { { "get_ActivationMode", (void *)cw_mode }, { NULL, NULL } };
static const WM M_CWS[] = { { "GetForCurrentThread", (void *)cw_get }, { NULL, NULL } };
static const WM M_CCF[] = { { "CreateCursor", (void *)cc_make }, { NULL, NULL } };

/* ICoreWindowInterop: not in the metadata, for programs that want the window's handle (and for swap chains) */
static HRESULT WINAPI wi_wnd(XF *t, HWND *out) { if (!out) return E_POINTER; *out = DV->h; return S_OK; }
static HRESULT WINAPI wi_handled(XF *t, BYTE on) { (void)t; (void)on; return S_OK; }
static void *const V_CWI[] = { (void *)xi_qi, (void *)xi_add, (void *)xi_rel, (void *)wi_wnd, (void *)wi_handled };
const WX wrt_x_core[] = { { "Windows.UI.Core.CoreWindow", { 0x45D64A29, 0xA63E, 0x4CB6, { 0xB4, 0x98, 0x57, 0x81, 0xD2, 0x98, 0xCB, 0x4F } }, V_CWI }, { NULL } };

/* ---- making a view ------------------------------------------------------------------------------------ */
void wc_show(CVIEW *v)
{
    int mode = SW_SHOWNORMAL;
    if (IsIconic(v->h)) { ShowWindow(v->h, SW_RESTORE); return; }
    if (!v->shown) {
        FSIZE s; WO *a;
        if (v->max) mode = SW_SHOWMAXIMIZED;
        v->shown = 1; size_of(v, &s); { int other = v->w != s.w || v->hh != s.h; v->w = s.w; v->hh = s.h; if (other && v->sized) v->sized(v); }        /* (WM_SIZE below: only when it is another one) */
        if (v->full) wd_full(v, 1); else ShowWindow(v->h, mode);
        if (!v->max) size_keep(v);
        UpdateWindow(v->h);
        if (!v->visible) { v->visible = 1; if ((a = args("Windows.UI.Core.VisibilityChangedEventArgs")) != NULL) { put_b(a, "Visible", 1); fire(v, "VisibilityChanged", a); } }
    }
    SetForegroundWindow(v->h);
}
/* the size a program's window had the last time (Windows keeps it, not the program: "Auto" of PreferredLaunchWindowingMode) */
static const char *sizefile(void) { static char f[MAX_PATH + 16]; if (!f[0]) { WideCharToMultiByte(CP_ACP, 0, wrt_datadirw(4), -1, f, MAX_PATH, NULL, NULL); lstrcatA(f, "\\WINDOW.INI"); } return f; }
static void size_keep(CVIEW *v)
{
    WINDOWPLACEMENT p; char b[60]; if (!v->ismain || v->full) return; memset(&p, 0, sizeof p); p.length = sizeof p; if (!GetWindowPlacement(v->h, &p)) return;
    if (v->max) wsprintfA(b, "0,0,1"); else wsprintfA(b, "%ld,%ld,%d", p.rcNormalPosition.right - p.rcNormalPosition.left, p.rcNormalPosition.bottom - p.rcNormalPosition.top, IsZoomed(v->h) ? 1 : 0);
    WritePrivateProfileStringA("Window", "Size", b, sizefile());
}
static int size_last(int *w, int *h)
{
    char b[60], *p = b; int z; if (!GetPrivateProfileStringA("Window", "Size", "", b, sizeof b, sizefile())) return 0;
    { int v[3], i; for (i = 0; i < 3; i++) { v[i] = 0; for (; *p >= '0' && *p <= '9'; p++) v[i] = v[i] * 10 + *p - '0'; if (*p == ',') p++; } *w = v[0]; *h = v[1]; z = v[2]; } return z ? 2 : *w > 100 && *h > 60 ? 1 : 0;
}
static void registered(void)
{
    static int reg; WNDCLASSA c;
    if (!reg) {
        reg = 1; g_first = RegisterWindowMessageA("RetroExtender.FirstPicture"); memset(&c, 0, sizeof c); c.lpfnWndProc = proc; c.hInstance = wrt_inst; c.lpszClassName = "Windows.UI.Core.CoreWindow"; c.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS; RegisterClassA(&c);
        c.lpfnWndProc = qproc; c.lpszClassName = "REXWRT.Tasks"; c.style = 0; RegisterClassA(&c);
    }
}
CVIEW *wc_make(int is_main)
{
    CVIEW *v = (CVIEW *)wrt_alloc(sizeof *v); const WPK *p = wrt_package(); RECT r, wa; char title[128]; FSIZE want; HICON ic;
    if (!v) return NULL;
    if (g_tls == 0xFFFFFFFFUL) g_tls = TlsAlloc();
    registered();
    v->tid = GetCurrentThreadId(); v->ismain = is_main; v->minw = 192; v->minh = 48; v->back = RGB(255, 255, 255); wd_colour(p->bg, &v->back);
    TlsSetValue(g_tls, v);
    lstrcpyA(title, p->display[0] ? p->display : p->name[0] ? p->name : "Application");
    wa.left = wa.top = 0; wa.right = GetSystemMetrics(SM_CXSCREEN); wa.bottom = GetSystemMetrics(SM_CYSCREEN);
    want.w = 0; if (wd_launch(&want, &v->full)) { r.left = r.top = 0; r.right = (int)want.w; r.bottom = (int)want.h; } else { r.left = r.top = 0; r.right = 1024; r.bottom = 768; }
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE); r.right -= r.left; r.bottom -= r.top;
    if (is_main && !v->full && !(want.w > 0)) { int lw, lh, k = size_last(&lw, &lh); if (k == 1 && lw <= wa.right && lh <= wa.bottom) { r.right = lw; r.bottom = lh; } else if (k == 2) r.right = wa.right + 1; }
    if (r.right > wa.right || r.bottom > wa.bottom) { v->max = 1; r.right = wa.right - wa.right / 8; r.bottom = wa.bottom - wa.bottom / 8; }
    v->h = CreateWindowA("Windows.UI.Core.CoreWindow", title, WS_OVERLAPPEDWINDOW, (wa.right - r.right) / 2, (wa.bottom - r.bottom) / 2, r.right, r.bottom, NULL, NULL, wrt_inst, NULL);
    v->hq = CreateWindowA("REXWRT.Tasks", "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, wrt_inst, NULL);
    if (!v->h || !v->hq) { wrt_log("no window: error %lu", GetLastError()); return NULL; }
    if (v->max && !v->full) {                                /* the program asks for the size before it is seen: the one it will have */
        RECT q; WINDOWPLACEMENT w; memset(&w, 0, sizeof w); w.length = sizeof w; GetWindowPlacement(v->h, &w); q.left = -GetSystemMetrics(SM_CXFRAME); q.top = -GetSystemMetrics(SM_CYFRAME);
        MoveWindow(v->h, q.left, q.top, wa.right - 2 * q.left, wa.bottom - 2 * q.top, FALSE); (void)w;
    } else if (v->full) { SetWindowLongA(v->h, GWL_STYLE, (LONG)WS_POPUP); MoveWindow(v->h, 0, 0, wa.right, wa.bottom, FALSE); }
    if ((ic = wd_icon()) != NULL) { SetClassLongA(v->h, GCL_HICON, (LONG)ic); }
    v->win = wo_new("Windows.UI.Core.CoreWindow"); v->disp = wo_new("Windows.UI.Core.CoreDispatcher"); v->view = wo_new("Windows.ApplicationModel.Core.CoreApplicationView"); if (!v->win || !v->disp || !v->view) return NULL;
    v->win->d = v->disp->d = v->view->d = v;
    v->next = g_views; g_views = v; if (is_main) g_main = v->view;
    return v;
}

CVIEW *wc_isle(HWND parent)
{
    CVIEW *v = (CVIEW *)wrt_alloc(sizeof *v), *p = wc_view(); if (!v || !p) return NULL; while (p->prime) p = p->prime; registered();
    v->tid = GetCurrentThreadId(); v->prime = p; v->shown = v->visible = v->drawn = 1; v->back = RGB(255, 255, 255); v->disp = p->disp; wo_ref(p->disp); v->hq = p->hq; v->win = wo_new("Windows.UI.Core.CoreWindow"); v->view = wo_new("Windows.ApplicationModel.Core.CoreApplicationView"); if (!v->win || !v->view) return NULL;
    v->win->d = v->view->d = v; v->next = g_views; g_views = v; v->h = CreateWindowA("Windows.UI.Core.CoreWindow", "", WS_CHILD | WS_CLIPSIBLINGS | WS_VISIBLE, 0, 0, 0, 0, parent, NULL, wrt_inst, NULL); return v->h ? v : NULL;
}
CVIEW *wc_worker(void)
{
    CVIEW *v; if (g_tls == 0xFFFFFFFFUL) g_tls = TlsAlloc();
    if ((v = (CVIEW *)wrt_alloc(sizeof *v)) == NULL) return NULL; registered();
    v->tid = GetCurrentThreadId(); TlsSetValue(g_tls, v); v->disp = wo_new("Windows.UI.Core.CoreDispatcher"); v->hq = CreateWindowA("REXWRT.Tasks", "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, wrt_inst, NULL);
    if (!v->disp || !v->hq) return NULL;
    v->disp->d = v; return v;
}

/* ---- CoreApplicationView ------------------------------------------------------------------------------------ */
static HRESULT WINAPI av_win(WF *t, void **out) { if (!out) return E_POINTER; return wo_give(DV->win, out); }
static HRESULT WINAPI av_disp(WF *t, void **out) { if (!out) return E_POINTER; return wo_give(DV->disp, out); }
static HRESULT WINAPI av_main(WF *t, BYTE *out) { if (!out) return E_POINTER; *out = (BYTE)DV->ismain; return S_OK; }
static HRESULT WINAPI av_no(WF *t, BYTE *out) { (void)t; if (!out) return E_POINTER; *out = 0; return S_OK; }
static HRESULT WINAPI av_titlebar(WF *t, void **out)
{
    WO *o; BYTE b = 1; double z = 0;
    if (!out) return E_POINTER;
    if (!wrt_prop(t->o, "*bar") && (o = args("Windows.ApplicationModel.Core.CoreApplicationViewTitleBar")) != NULL) { wrt_put(o, "IsVisible", 'b', &b, 1); wrt_put(o, "Height", 'd', &z, 8); wrt_put_own(t->o, "*bar", o); }
    if ((*out = wrt_get_o(t->o, "*bar")) == NULL) return E_OUTOFMEMORY;
    ADDREF(*out);
    return S_OK;
}
static HRESULT set_of(WO *o, void **out) { if (!out) return E_POINTER; if (!wrt_prop(o, "*props")) wrt_put_own(o, "*props", wo_new("Windows.Foundation.Collections.PropertySet")); if ((*out = wrt_get_o(o, "*props")) == NULL) return E_OUTOFMEMORY; ADDREF(*out); return S_OK; }
static HRESULT WINAPI av_props(WF *t, void **out) { return set_of(t->o, out); }
static const WM M_AV[] = { { "get_CoreWindow", (void *)av_win }, { "get_IsMain", (void *)av_main }, { "get_IsHosted", (void *)av_no }, { NULL, NULL } };
static const WM M_AV2[] = { { "get_Dispatcher", (void *)av_disp }, { NULL, NULL } };
static const WM M_AV3[] = { { "get_IsComponent", (void *)av_no }, { "get_TitleBar", (void *)av_titlebar }, { NULL, NULL } };
static const WM M_AV5[] = { { "get_Properties", (void *)av_props }, { NULL, NULL } };

/* ---- CoreApplication ------------------------------------------------------------------------------------------- */
WO *wc_launch(void)                                          /* LaunchActivatedEventArgs of an ordinary start */
{
    WO *a = args("Windows.ApplicationModel.Activation.LaunchActivatedEventArgs"), *s; FRECT r; CVIEW *v = wc_view(); HS h; const WPK *p = wrt_package();
    if (!a) return NULL;
    wrt_put_i(a, "Kind", 0); wrt_put_i(a, "PreviousExecutionState", 0); h = hs_a(p->app[0] ? p->app : "App"); wrt_put_s(a, "TileId", h); hs_del(h); wrt_put_s(a, "Arguments", NULL); put_b(a, "PrelaunchActivated", 0); { WO *u = wrt_user(); if (u) wrt_put_o(a, "User", wo_def(u)); }
    if ((s = args("Windows.ApplicationModel.Activation.SplashScreen")) != NULL) { memset(&r, 0, sizeof r); if (v) wd_splashrect(v, &r); wrt_put(s, "ImageLocation", 'v', &r, 16); if (v) { wo_ref(s); v->splash = s; } wrt_put_own(a, "SplashScreen", s); }
    return a;
}
void wc_drawn(CVIEW *v)                                      /* the first picture of the program's own is there */
{ if (v->drawn) return; v->drawn = 1; if (v->splash) { wrt_fire_own(v->splash, "Dismissed", NULL); wo_rel(v->splash); v->splash = NULL; } }

typedef struct { IUnknown *src; HRESULT hr; void (*body)(void *); void *ctx; } RUN;
static HRESULT frame(IUnknown *src)
{
    IUnknown *fv = NULL; HRESULT hr; CVIEW *v; WO *a; HS id;
    if ((v = wc_make(1)) == NULL) return E_FAIL;
    hr = ((HRESULT (WINAPI *)(void *, void **))VT(src)[6])(src, (void **)&fv); if (FAILED(hr) || !fv) { wrt_log("IFrameworkViewSource.CreateView: %08lX", hr); return FAILED(hr) ? hr : E_FAIL; }
    if (FAILED(hr = ((HRESULT (WINAPI *)(void *, void *))VT(fv)[6])(fv, wo_def(v->view)))) { wrt_log("IFrameworkView.Initialize: %08lX", hr); goto end; }
    if (FAILED(hr = ((HRESULT (WINAPI *)(void *, void *))VT(fv)[7])(fv, wo_def(v->win)))) { wrt_log("IFrameworkView.SetWindow: %08lX", hr); goto end; }
    id = hs_a(wrt_package()->entry); hr = ((HRESULT (WINAPI *)(void *, HS))VT(fv)[8])(fv, id); hs_del(id); if (FAILED(hr)) { wrt_log("IFrameworkView.Load: %08lX", hr); goto end; }
    if ((a = wc_launch()) != NULL) { void *q = NULL; if (SUCCEEDED(wo_qi(a, wrt_iid("Windows.ApplicationModel.Activation.IActivatedEventArgs"), &q))) { wrt_fire_own(v->view, "Activated", q); RELEASE(q); } wo_rel(a); }
    if (FAILED(hr = ((HRESULT (WINAPI *)(void *))VT(fv)[9])(fv))) wrt_log("IFrameworkView.Run: %08lX", hr);
    ((HRESULT (WINAPI *)(void *))VT(fv)[10])(fv);
end:
    RELEASE(fv); if (v->h) { v->closed = 1; DestroyWindow(v->h); }
    return hr;
}
static DWORD WINAPI view_thread(LPVOID p)
{
    RUN *r = (RUN *)p; typedef HRESULT (WINAPI *P)(int); P f = (P)wrt_shim("RoInitialize"); FARPROC u = wrt_shim("RoUninitialize");
    if (f) f(0);                                             /* a single-threaded apartment */
    if (r->body) { r->body(r->ctx); r->hr = S_OK; } else r->hr = frame(r->src);
    if (u) u();
    return 0;
}
HRESULT wc_run(void (*body)(void *), void *ctx, IUnknown *src)
{
    RUN r; HANDLE t; DWORD id;
    r.src = src; r.body = body; r.ctx = ctx; r.hr = E_FAIL;
    t = CreateThread(NULL, 0, view_thread, &r, 0, &id); if (!t) return E_OUTOFMEMORY;
    WaitForSingleObject(t, INFINITE); CloseHandle(t);
    return r.hr;
}
static HRESULT WINAPI ca_run(WF *t, IUnknown *src) { (void)t; if (!src) return E_POINTER; if (g_main) return WE_ILLEGAL; return wc_run(NULL, NULL, src); }
static HRESULT WINAPI ca_id(WF *t, HS *out) { (void)t; if (!out) return E_POINTER; *out = hs_a(wrt_package()->app); return S_OK; }
static HRESULT WINAPI ca_props(WF *t, void **out) { return set_of(t->o, out); }
static HRESULT WINAPI ca_view(WF *t, void **out) { CVIEW *v = wc_view(); (void)t; if (!out) return E_POINTER; *out = NULL; return v ? wo_give(v->view, out) : wc_none(); }
static HRESULT WINAPI ca_main(WF *t, void **out) { (void)t; if (!out) return E_POINTER; *out = NULL; return g_main ? wo_give(g_main, out) : wc_none(); }
static HRESULT WINAPI ca_views(WF *t, void **out) { WO *l = wv_view("Windows.ApplicationModel.Core.CoreApplicationView"); CVIEW *v; (void)t; if (!out) return E_POINTER; *out = NULL; if (!l) return E_OUTOFMEMORY; for (v = g_views; v; v = v->next) if (!v->closed) { void *p = wo_def(v->view); wv_add(l, &p); } return wo_out(l, out); }
static HRESULT WINAPI ca_exit(WF *t) { WO *app = t->o; wrt_fire(app, "Exiting", NULL, NULL); wrt_log("CoreApplication.Exit"); ExitProcess(0); return S_OK; }
static HRESULT WINAPI ca_use(WF *t) { (void)t; return S_OK; }   /* counts who uses a program that has no window: nothing hangs on it here */
static HRESULT WINAPI ca_pre(WF *t, BYTE on) { (void)t; (void)on; return S_OK; }        /* a wish: this program may be started in advance (never done here) */
static const WM M_CA[] = { { "get_Id", (void *)ca_id }, { "get_Properties", (void *)ca_props }, { "GetCurrentView", (void *)ca_view }, { "Run", (void *)ca_run }, { NULL, NULL } };
static const WM M_CA2[] = { { "EnablePrelaunch", (void *)ca_pre }, { NULL, NULL } };
static const WM M_CAI[] = { { "get_Views", (void *)ca_views }, { "get_MainView", (void *)ca_main }, { NULL, NULL } };
static const WM M_CAX[] = { { "Exit", (void *)ca_exit }, { NULL, NULL } };
static const WM M_CAU[] = { { "*", (void *)ca_use }, { NULL, NULL } };

/* ---- PointerPoint, PointerDevice: the statics ------------------------------------------------------------------------- */
static HRESULT WINAPI pp_cur(WF *t, DWORD id, void **out) { CVIEW *v = wc_view(); (void)t; (void)id; if (!out) return E_POINTER; *out = NULL; if (!v) return wc_none(); return wo_out(wc_point(v->px, v->py, v->keys, 0, 0, 0), out); }
static HRESULT WINAPI pp_inter(WF *t, DWORD id, void **out) { WO *l, *p; void *q; CVIEW *v = wc_view(); (void)t; (void)id; if (!out) return E_POINTER; *out = NULL; if (!v) return wc_none(); l = wv_new("Windows.UI.Input.PointerPoint"); p = wc_point(v->px, v->py, v->keys, 0, 0, 0); if (!l || !p) return E_OUTOFMEMORY; q = wo_def(p); wv_add(l, &q); wo_rel(p); return wo_out(l, out); }
static HRESULT WINAPI pd_get(WF *t, DWORD id, void **out) { (void)t; (void)id; if (!out) return E_POINTER; return wo_give(mouse(), out); }
static HRESULT WINAPI pd_all(WF *t, void **out) { WO *l = wv_view("Windows.Devices.Input.PointerDevice"); void *p; (void)t; if (!out) return E_POINTER; *out = NULL; if (!l) return E_OUTOFMEMORY; if (GetSystemMetrics(SM_MOUSEPRESENT) && mouse()) { p = wo_def(mouse()); wv_add(l, &p); } return wo_out(l, out); }
static const WM M_PPS[] = { { "GetCurrentPoint#6", (void *)pp_cur }, { "GetIntermediatePoints#7", (void *)pp_inter }, { NULL, NULL } };
static const WM M_PDS[] = { { "GetPointerDevice", (void *)pd_get }, { "GetPointerDevices", (void *)pd_all }, { NULL, NULL } };

const WI wrt_i_core[] = {
    { "Windows.UI.Core.ICoreDispatcher", M_CD, 0 }, { "Windows.UI.Core.ICoreDispatcher2", M_CD2, 0 }, { "Windows.UI.Core.ICoreDispatcherWithTaskPriority", M_CDP, 0 }, { "Windows.UI.Core.ICoreWindow", M_CW, 0 }, { "Windows.UI.Core.ICoreWindow2", M_CW2, 0 }, { "Windows.UI.Core.ICoreWindow5", M_CW5, 0 },
    { "Windows.UI.Core.ICoreWindowStatic", M_CWS, 0 }, { "Windows.UI.Core.ICoreCursorFactory", M_CCF, 0 }, { "Windows.UI.Core.IPointerEventArgs", M_PE, 0 }, { "Windows.UI.Input.IPointerPointProperties", M_PPP, 0 }, { "Windows.ApplicationModel.ISuspendingOperation", M_SO, 0 }, { "Windows.ApplicationModel.ISuspendingDeferral", M_SD, 0 },
    { "Windows.ApplicationModel.Core.ICoreApplicationView", M_AV, 0 }, { "Windows.ApplicationModel.Core.ICoreApplicationView2", M_AV2, 0 }, { "Windows.ApplicationModel.Core.ICoreApplicationView3", M_AV3, 0 }, { "Windows.ApplicationModel.Core.ICoreApplicationView5", M_AV5, 0 },
    { "Windows.ApplicationModel.Core.ICoreApplication", M_CA, 0 }, { "Windows.ApplicationModel.Core.ICoreApplication2", M_CA2, 0 }, { "Windows.ApplicationModel.Core.ICoreImmersiveApplication", M_CAI, 0 }, { "Windows.ApplicationModel.Core.ICoreApplicationExit", M_CAX, 0 }, { "Windows.ApplicationModel.Core.ICoreApplicationUseCount", M_CAU, 0 },
    { "Windows.UI.Input.IPointerPointStatics", M_PPS, 0 }, { "Windows.Devices.Input.IPointerDeviceStatics", M_PDS, 0 }, { NULL, NULL, 0 } };
const WC wrt_c_core[] = { { "Windows.UI.Core.CoreCursor", NULL, 1 }, { NULL, NULL, 0 } };
