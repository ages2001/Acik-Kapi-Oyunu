/*
 * wrtisle.c - RetroExtender's Windows Runtime: XAML inside the windows of an ordinary program (XAML islands)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * DesktopWindowXamlSource puts a page into a child window of a window the
 * program has made itself (IDesktopWindowXamlSourceNative.AttachToWindow).
 * Such a program has a message loop of its own; the windows made here only
 * answer what it hands out.  A thread can have several of them: the view that
 * is asked is the one whose window gets the message (wrtcore.c).
 *
 * Popups, flyouts and menus may be larger than the little window they belong
 * to, so each of them that is open gets a window of its own beside it on the
 * screen; what the mouse does there is handed to the island in its own
 * coordinates.
 */
#include "wrtxaml.h"
#include "wrtcore.h"
#define WUX "Windows.UI.Xaml."
#define WUH "Windows.UI.Xaml.Hosting."
#define NPOP 16
typedef struct { XE *pop; HWND h; HDC mem; HBITMAP bm, old; int bw, bh, x, y; HBITMAP back; HWND was; } PW;         /* back: a dialog: what was on the screen there; was: who had the keyboard before it; x, y: its corner in the island's coordinates */
typedef struct ISLE { struct ISLE *next; CVIEW *v; XW *w; WO *src; HWND parent; PW p[NPOP]; } ISLE;
static ISLE *g_isle; static HHOOK g_hook; static int g_nopen;
static ISLE *isle_of(XW *w) { ISLE *i; for (i = g_isle; i && i->w != w; i = i->next) ; return i; }
/* what is seen where a page paints nothing: white, or the frame that the program's window has let into its client area (REXSHIM, shimapi429.c) */
COLORREF isle_ground(XW *w)
{ HWND h, p; DWORD g; if (!isle_of(w)) return xa_dark ? RGB(32, 32, 32) : RGB(255, 255, 255); for (h = w->v->h; (GetWindowLongA(h, GWL_STYLE) & WS_CHILD) && (p = GetParent(h)) != NULL; h = p) ; g = (DWORD)GetPropA(h, "RXGLASS"); return g & 0x01000000UL ? (COLORREF)(g & 0xFFFFFFUL) : xa_dark ? RGB(32, 32, 32) : RGB(255, 255, 255); }
static ISLE *isle_win(HWND h, int *k) { ISLE *i; int j; for (i = g_isle; i; i = i->next) for (j = 0; j < NPOP; j++) if (i->p[j].h && i->p[j].h == h) { *k = j; return i; } return NULL; }

/* ---- the windows of popups --------------------------------------------------------------------------------------- */
static LRESULT CALLBACK pproc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    int k; ISLE *i = isle_win(h, &k); PW *p; if (!i) return DefWindowProcA(h, m, w, l); p = &i->p[k];
    if (m >= WM_MOUSEFIRST && m <= 0x209) return SendMessageA(i->v->h, m, w, MAKELPARAM((short)LOWORD(l) + p->x, (short)HIWORD(l) + p->y));
    switch (m) {
    case WM_MOUSEWHEEL: return SendMessageA(i->v->h, m, w, l);
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { SetCursor(LoadCursor(NULL, IDC_ARROW)); return TRUE; } break;
    case WM_PAINT: {
        PAINTSTRUCT s; HDC dc = BeginPaint(h, &s), d; RECT r; GetClientRect(h, &r);
        if (!p->bm || p->bw != r.right || p->bh != r.bottom) { if (p->mem) { SelectObject(p->mem, p->old); DeleteObject(p->bm); DeleteDC(p->mem); } d = GetDC(h); p->mem = CreateCompatibleDC(d); p->bm = CreateCompatibleBitmap(d, r.right, r.bottom); ReleaseDC(h, d); p->old = SelectObject(p->mem, p->bm); p->bw = r.right; p->bh = r.bottom; }
        if (p->back) { HDC b = CreateCompatibleDC(dc); HGDIOBJ o = SelectObject(b, p->back); BitBlt(p->mem, 0, 0, r.right, r.bottom, b, 0, 0, SRCCOPY); SelectObject(b, o); DeleteDC(b); }
        xw_paint_popup(i->w, p->pop, p->mem, &r, p->x, p->y, p->back != NULL); BitBlt(dc, 0, 0, r.right, r.bottom, p->mem, 0, 0, SRCCOPY); EndPaint(h, &s); return 0; }
    }
    return DefWindowProcA(h, m, w, l);
}
static void pw_end(PW *p) { HWND h = p->h; if (p->mem) { SelectObject(p->mem, p->old); DeleteObject(p->bm); DeleteDC(p->mem); } if (p->back) { DeleteObject(p->back); if (IsWindow(p->was)) SetFocus(p->was); } memset(p, 0, sizeof *p); if (h) DestroyWindow(h); }
/* a click anywhere else closes what goes by it; so does the window losing its place */
static LRESULT CALLBACK mouse(int code, WPARAM w, LPARAM l)
{
    if (code >= 0 && (w == WM_LBUTTONDOWN || w == WM_RBUTTONDOWN || w == WM_MBUTTONDOWN || w == WM_NCLBUTTONDOWN || w == WM_NCRBUTTONDOWN)) {
        HWND h = ((MOUSEHOOKSTRUCT *)l)->hwnd; ISLE *i; int k, eaten = 0; if (!isle_win(h, &k)) for (i = g_isle; i; i = i->next) if (i->v->h != h) while (pop_light(i->w)) eaten = 1; if (eaten) return 1;
    }
    return CallNextHookEx(g_hook, code, w, l);
}
/* the islands themselves may be about to be painted, and stand empty on the screen: their last picture, where nothing lies over them */
static void last(HDC dc, int left, int top, HWND main)
{
    ISLE *i; HWND s; RECT r; int n, k = 0; for (i = g_isle; i; i = i->next) if (i->w->mem && i->v->h != main && IsWindowVisible(i->v->h) && GetParent(i->v->h) == GetParent(main)) k++;          /* (one that was made only for the dialog, over the others, has nothing to show) */
    for (i = g_isle; i; i = i->next) if ((!k || i->v->h != main) && i->w->mem && IsWindowVisible(i->v->h) && (i->v->h == main || GetParent(i->v->h) == GetParent(main))) {
        GetWindowRect(i->v->h, &r); n = SaveDC(dc); IntersectClipRect(dc, r.left - left, r.top - top, r.right - left, r.bottom - top); for (s = GetWindow(i->v->h, GW_HWNDPREV); s; s = GetWindow(s, GW_HWNDPREV)) if (IsWindowVisible(s) && s != main) { RECT q; GetWindowRect(s, &q); ExcludeClipRect(dc, q.left - left, q.top - top, q.right - left, q.bottom - top); }
        BitBlt(dc, r.left - left, r.top - top, i->w->bw, i->w->bh, i->w->mem, 0, 0, SRCCOPY); RestoreDC(dc, n);
    }
}
void isle_popups(XW *w)                                      /* after a layout: which of them are open, and where */
{
    ISLE *i = isle_of(w), *q; XE *a[16]; int n, k, j, open = 0; float x, y; POINT o; RECT r; static int reg; if (!i) return;
    if (!reg) { WNDCLASSA c; reg = 1; memset(&c, 0, sizeof c); c.lpfnWndProc = pproc; c.hInstance = wrt_inst; c.lpszClassName = "REXWRT.Popup"; c.style = CS_SAVEBITS | CS_DBLCLKS; RegisterClassA(&c); }
    n = pop_all(w, a); for (j = 0; j < NPOP; j++) if (i->p[j].pop) { for (k = 0; k < n && a[k] != i->p[j].pop; k++) ; if (k == n || !a[k]->kid) pw_end(&i->p[j]); }
    for (k = 0; k < n; k++) if (a[k]->kid && a[k]->kid->w >= 1 && a[k]->kid->h >= 1) {
        PW *p; for (j = 0; j < NPOP && i->p[j].pop != a[k]; j++) ; if (j == NPOP) { for (j = 0; j < NPOP && i->p[j].pop; j++) ; if (j == NPOP) break; } p = &i->p[j];
        xe_where(a[k]->kid, &x, &y); p->x = (int)x; p->y = (int)y; o.x = p->x; o.y = p->y; ClientToScreen(i->v->h, &o); r.left = o.x; r.top = o.y; r.right = (int)(a[k]->kid->w + 0.5f); r.bottom = (int)(a[k]->kid->h + 0.5f);
        if (!p->h && wrt_get_i(a[k]->o, "*full", 0)) {       /* over the whole island, also over what the program has put on it: the picture of that lies under it, and the keyboard is the dialog's */
            HDC s = GetDC(NULL), m; ISLE *z; HWND up = GetParent(i->v->h); for (z = g_isle; z && !(z != i && IsWindowVisible(z->v->h) && GetParent(z->v->h) == up); z = z->next) ;
            if (z) { ShowWindow(i->v->h, SW_HIDE); RedrawWindow(up, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW); }          /* made for the dialog alone: what it covers comes to light once more */
            m = CreateCompatibleDC(s); if (m && (p->back = CreateCompatibleBitmap(s, r.right, r.bottom)) != NULL) { HGDIOBJ b = SelectObject(m, p->back); BitBlt(m, 0, 0, r.right, r.bottom, s, r.left, r.top, SRCCOPY); last(m, r.left, r.top, i->v->h); SelectObject(m, b); } if (m) DeleteDC(m); ReleaseDC(NULL, s); if (z) ShowWindow(i->v->h, SW_SHOWNA); p->was = GetFocus(); SetFocus(i->v->h);
        }
        if (!p->h) { p->pop = a[k]; p->h = CreateWindowExA(WS_EX_TOPMOST, "REXWRT.Popup", "", WS_POPUP, r.left, r.top, r.right, r.bottom, GetParent(i->v->h), NULL, wrt_inst, NULL); if (!p->h) { p->pop = NULL; continue; } }
        SetWindowPos(p->h, HWND_TOPMOST, r.left, r.top, r.right, r.bottom, SWP_NOACTIVATE | SWP_SHOWWINDOW); InvalidateRect(p->h, NULL, FALSE);
    }
    for (q = g_isle; q; q = q->next) for (j = 0; j < NPOP; j++) if (q->p[j].pop) open++;
    if (open && !g_hook) g_hook = SetWindowsHookExA(WH_MOUSE, mouse, NULL, GetCurrentThreadId()); else if (!open && g_hook) { UnhookWindowsHookEx(g_hook); g_hook = NULL; } g_nopen = open;
}
void isle_redraw(XW *w) { ISLE *i = isle_of(w); int j; if (i) for (j = 0; j < NPOP; j++) if (i->p[j].h) InvalidateRect(i->p[j].h, NULL, FALSE); }
int isle_room(XW *w, float *l, float *t, float *r, float *b) /* where on the screen, in the island's coordinates; 0: it is no island */
{ ISLE *i = isle_of(w); POINT p; if (!i) return 0; p.x = p.y = 0; ClientToScreen(i->v->h, &p); *l = (float)-p.x; *t = (float)-p.y; *r = (float)(GetSystemMetrics(SM_CXSCREEN) - p.x); *b = (float)(GetSystemMetrics(SM_CYSCREEN) - p.y); return 1; }
int isle_over(XW *w)                                         /* the mouse is on one of its popups */
{ ISLE *i = isle_of(w); POINT p; HWND h; int j; if (!i) return 0; GetCursorPos(&p); h = WindowFromPoint(p); for (j = 0; j < NPOP; j++) if (i->p[j].h && i->p[j].h == h) return 1; return 0; }

/* ---- WindowsXamlManager, DesktopWindowXamlSource -------------------------------------------------------------------- */
static CVIEW *base(void)                                     /* this thread can have XAML: a dispatcher, an Application */
{
    static WO *app; CVIEW *v = wc_view(); if (!v) v = wc_worker(); if (v && !xa_app() && !app) app = wo_new(WUX "Application"); return v;
}
static HRESULT WINAPI wm_start(WF *t, void **out) { WO *o; (void)t; if (!out) return E_POINTER; *out = NULL; if (!base() || (o = wo_new(WUH "WindowsXamlManager")) == NULL) return E_OUTOFMEMORY; return wo_out(o, out); }
static const WM M_XMS[] = { { "InitializeForCurrentThread", (void *)wm_start }, { NULL, NULL } };
/* The page has a root (XamlRoot, theme) as soon as it is put in; the window waits in one that nobody sees until the program says where it belongs. */
static ISLE *isle_new(WO *o)
{
    ISLE *i = (ISLE *)wrt_get_i(o, "*isle", 0); CVIEW *b; if (i) return i; if ((b = base()) == NULL || (i = (ISLE *)wrt_alloc(sizeof *i)) == NULL) return NULL; while (b->prime) b = b->prime;
    if ((i->v = wc_isle(b->hq)) == NULL || (i->w = xw_make(i->v)) == NULL) { wrt_free(i); return NULL; } i->src = o; i->next = g_isle; g_isle = i; wrt_put_i(o, "*isle", (int)i); return i;
}
static HRESULT src_init(WO *o) { (void)o; return base() ? S_OK : E_FAIL; }
#define ISL ((ISLE *)wrt_get_i(t->o, "*isle", 0))
static HRESULT WINAPI ds_content(WF *t, void **out) { void *p = wrt_get_o(t->o, "Content"); if (!out) return E_POINTER; if ((*out = p) != NULL) ADDREF(p); return S_OK; }
static HRESULT WINAPI ds_setcontent(WF *t, void *p) { ISLE *i; if (p && !xe_from(p)) return E_INVALIDARG; if ((i = isle_new(t->o)) == NULL) return E_OUTOFMEMORY; wrt_put_o(t->o, "Content", p); xw_content(i->w, p); return S_OK; }
static HRESULT WINAPI ds_focus(WF *t, BYTE *out) { ISLE *i = ISL; if (!out) return E_POINTER; *out = (BYTE)(i && GetFocus() == i->v->h); return S_OK; }
static HRESULT WINAPI ds_nav(WF *t, void *req, void **out)   /* the keyboard comes in from the program's own controls */
{
    ISLE *i = ISL; WO *r, *q = wo_of(req); BYTE yes = 0; int why = q ? wrt_get_i(q, "Reason", 0) : 0; if (!out) return E_POINTER; *out = NULL;          /* XamlSourceFocusNavigationReason: 0 by the program, 1 restore, 3 first, 4 last */
    if (i) { SetFocus(i->v->h); xw_first(i->w, why == 4 ? 1 : 0, why == 1); yes = 1; }
    if ((r = wo_new(WUH "XamlSourceFocusNavigationResult")) == NULL) return E_OUTOFMEMORY; wrt_put(r, "WasFocusMoved", 'b', &yes, 1); return wo_out(r, out);
}
static HRESULT WINAPI ds_close(WF *t)
{
    ISLE *i = ISL, **q; int j; if (!i) return S_OK; wrt_put_i(t->o, "*isle", 0); xw_content(i->w, NULL); for (j = 0; j < NPOP; j++) if (i->p[j].pop) pw_end(&i->p[j]); for (q = &g_isle; *q; q = &(*q)->next) if (*q == i) { *q = i->next; break; }
    if (IsWindow(i->v->h)) DestroyWindow(i->v->h); i->v->closed = 1; return S_OK;             /* (the view stays: events of it may still be on their way) */
}
static const WM M_DS[] = { { "get_Content", (void *)ds_content }, { "put_Content", (void *)ds_setcontent }, { "get_HasFocus", (void *)ds_focus }, { "NavigateFocus", (void *)ds_nav }, { NULL, NULL } };
int isle_close(WF *t) { if (!t->o->c || strcmp(NM(t->o->c->name), WUH "DesktopWindowXamlSource")) return 0; ds_close(t); return 1; }        /* IClosable (wrtstor.c) */
/* IDesktopWindowXamlSourceNative, ...Native2 */
static HRESULT WINAPI na_attach(XF *t, HWND parent)
{
    ISLE *i; if (!IsWindow(parent)) return E_INVALIDARG; if ((i = isle_new(t->o)) == NULL) return E_OUTOFMEMORY; if (i->parent) return 0x8000FFFFL;
    i->parent = parent; SetParent(i->v->h, parent); i->w->shown = 1; xw_dirty(i->w); return S_OK;
}
static HRESULT WINAPI na_handle(XF *t, HWND *h) { ISLE *i = (ISLE *)wrt_get_i(t->o, "*isle", 0); if (!h) return E_POINTER; *h = i && i->parent ? i->v->h : NULL; return S_OK; }
static HRESULT WINAPI na_pre(XF *t, const MSG *m, BOOL *done)  /* keys that belong to what is open or has the keyboard there */
{ ISLE *i = (ISLE *)wrt_get_i(t->o, "*isle", 0); if (!done) return E_POINTER; *done = FALSE; if (i && m && m->message == WM_KEYDOWN && m->wParam == VK_ESCAPE && pop_light(i->w)) *done = TRUE; return S_OK; }
static void *const V_DS[] = { (void *)xi_qi, (void *)xi_add, (void *)xi_rel, (void *)na_attach, (void *)na_handle, (void *)na_pre };

const WI wrt_i_isle[] = { { WUH "IWindowsXamlManagerStatics", M_XMS, 0 }, { WUH "IDesktopWindowXamlSource", M_DS, 0 }, { NULL, NULL, 0 } };
const WC wrt_c_isle[] = { { WUH "DesktopWindowXamlSource", src_init, 1 }, { NULL, NULL, 0 } };
const WX wrt_x_isle[] = { { WUH "DesktopWindowXamlSource", { 0x3CBCF1BF, 0x2F76, 0x4E9C, { 0x96, 0xAB, 0xE8, 0x4B, 0x37, 0x97, 0x25, 0x54 } }, V_DS }, { WUH "DesktopWindowXamlSource", { 0xE3DCD8C7, 0x3057, 0x4692, { 0x99, 0xC3, 0x7B, 0x77, 0x20, 0xAF, 0xDA, 0x31 } }, V_DS }, { NULL } };
