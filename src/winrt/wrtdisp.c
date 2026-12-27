/*
 * wrtdisp.c - RetroExtender's Windows Runtime: what a program learns about its view, the display, the system's look
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * ApplicationView, DisplayInformation, DisplayProperties, UISettings,
 * AccessibilitySettings, SystemNavigationManager, InputPane, the splash
 * screen, the program's icon.
 */
#include "wrt.h"
#include "wrtcore.h"
#include "../common/rexlegacy.h"

#define OUTP(x) if (!out) return E_POINTER; *out = (x); return S_OK
static void put_b(WO *o, const char *k, int v) { BYTE b = (BYTE)(v != 0); wrt_put(o, k, 'b', &b, 1); }
int wd_colour(const char *s, COLORREF *c)                    /* "#RRGGBB", "#AARRGGBB", some names */
{
    static const struct { const char *n; DWORD v; } t[] = { { "transparent", 0xFFFFFFFFUL }, { "black", 0 }, { "white", 0xFFFFFF }, { "gray", 0x808080 }, { "red", 0xFF0000 }, { "green", 0x008000 }, { "blue", 0x0000FF }, { "yellow", 0xFFFF00 }, { "orange", 0xFFA500 } };
    DWORD v = 0; int n = 0, i;
    if (*s == '#') { for (s++; *s; s++, n++) v = v << 4 | (DWORD)(*s <= '9' ? *s - '0' : (*s | 32) - 'a' + 10); if (n != 6 && n != 8) return 0; *c = RGB(v >> 16 & 255, v >> 8 & 255, v & 255); return 1; }
    for (i = 0; i < (int)(sizeof t / sizeof t[0]); i++) if (!lstrcmpiA(s, t[i].n)) { if (t[i].v == 0xFFFFFFFFUL) return 0; *c = RGB(t[i].v >> 16, t[i].v >> 8 & 255, t[i].v & 255); return 1; }
    return 0;
}

/* ---- ApplicationView -------------------------------------------------------------- */
static FSIZE g_want; static int g_mode; static BYTE g_term;                              /* PreferredLaunchViewSize, -WindowingMode */
int wd_launch(FSIZE *s, int *full) { *full = g_mode == 2; if (g_mode == 1 && g_want.w > 0) { *s = g_want; return 1; } return 0; }
void wd_full(CVIEW *v, int on)
{
    if (on) {
        if (!v->full || !v->style) { v->style = GetWindowLongA(v->h, GWL_STYLE) | WS_OVERLAPPEDWINDOW; GetWindowRect(v->h, &v->was); }
        v->full = 1; SetWindowLongA(v->h, GWL_STYLE, (LONG)(WS_POPUP | WS_VISIBLE));
        SetWindowPos(v->h, HWND_TOP, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else if (v->full) {
        v->full = 0; SetWindowLongA(v->h, GWL_STYLE, v->style | WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        if (v->was.right <= v->was.left) { v->was.left = v->was.top = 20; v->was.right = 660; v->was.bottom = 500; }
        SetWindowPos(v->h, NULL, v->was.left, v->was.top, v->was.right - v->was.left, v->was.bottom - v->was.top, SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    }
}
static WO *view_of(CVIEW *v)
{
    if (!v->av && (v->av = wo_new("Windows.UI.ViewManagement.ApplicationView")) != NULL) { v->av->bag = 1; v->av->d = v; wrt_put_i(v->av, "Id", (int)v->tid); put_b(v->av, "IsScreenCaptureEnabled", 1); }
    return v->av;
}
void wd_changed(CVIEW *v) { if (v->av) wrt_fire_own(v->av, "VisibleBoundsChanged", NULL); }
#define DV ((CVIEW *)t->o->d)
static HRESULT WINAPI va_cur(WF *t, void **out) { CVIEW *v = wc_view(); (void)t; if (!out) return E_POINTER; *out = NULL; if (!v) return wrt_error(0x80070490L, "This thread has no view."); return wo_give(view_of(v), out); }
static HRESULT WINAPI va_orient(WF *t, int *out) { OUTP(DV->w >= DV->hh ? 0 : 1); }
static HRESULT WINAPI va_edge(WF *t, BYTE *out) { OUTP((BYTE)(DV->full || IsZoomed(DV->h))); }
static HRESULT WINAPI va_full(WF *t, BYTE *out) { OUTP((BYTE)(DV->full != 0)); }
static HRESULT WINAPI va_no(WF *t, BYTE *out) { (void)t; OUTP(0); }
static HRESULT WINAPI va_title(WF *t, HS s)
{
    char b[300], a[160]; const WPK *p = wrt_package();
    wrt_put_s(t->o, "Title", s); hs_to_a(s, a, sizeof a);
    if (a[0]) wsprintfA(b, "%s - %.128s", a, p->display[0] ? p->display : p->name); else wsprintfA(b, "%.128s", p->display[0] ? p->display : p->name);
    SetWindowTextA(DV->h, b);
    return S_OK;
}
static HRESULT WINAPI va_bounds(WF *t, FRECT *r) { POINT p; RECT c; if (!r) return E_POINTER; p.x = p.y = 0; ClientToScreen(DV->h, &p); GetClientRect(DV->h, &c); r->x = (float)p.x; r->y = (float)p.y; r->w = (float)c.right; r->h = (float)c.bottom; return S_OK; }
static HRESULT WINAPI va_setmode(WF *t, int m, BYTE *out) { if (!out) return E_POINTER; wrt_put_i(t->o, "DesiredBoundsMode", m); *out = 1; return S_OK; }       /* (nothing of the system's lies over a window here: both are the same) */
static HRESULT WINAPI va_getmode(WF *t, int *out) { OUTP(wrt_get_i(t->o, "DesiredBoundsMode", 0)); }
static HRESULT WINAPI va_bar(WF *t, void **out) { WO *o; if (!out) return E_POINTER; if (!wrt_prop(t->o, "*bar") && (o = wo_new("Windows.UI.ViewManagement.ApplicationViewTitleBar")) != NULL) { o->bag = 1; wrt_put_own(t->o, "*bar", o); } if ((*out = wrt_get_o(t->o, "*bar")) == NULL) return E_OUTOFMEMORY; ADDREF(*out); return S_OK; }
static HRESULT WINAPI va_enter(WF *t, BYTE *out) { if (!out) return E_POINTER; if (DV->shown) wd_full(DV, 1); else DV->full = 1; *out = 1; return S_OK; }
static HRESULT WINAPI va_leave(WF *t) { if (DV->shown) wd_full(DV, 0); else DV->full = 0; return S_OK; }
static HRESULT WINAPI va_nothing(WF *t) { (void)t; return S_OK; }              /* the system's bars: always there or not at all */
static HRESULT WINAPI va_resize(WF *t, FSIZE s, BYTE *out)
{
    RECT r; CVIEW *v = DV;
    if (!out) return E_POINTER;
    *out = 0; r.left = r.top = 0; r.right = (int)s.w; r.bottom = (int)s.h; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    if (v->full || r.right - r.left > GetSystemMetrics(SM_CXSCREEN) || r.bottom - r.top > GetSystemMetrics(SM_CYSCREEN) || s.w < v->minw || s.h < v->minh) return S_OK;
    if (IsZoomed(v->h)) ShowWindow(v->h, SW_RESTORE);
    { RECT n; int cx = GetSystemMetrics(SM_CXSCREEN), cy = GetSystemMetrics(SM_CYSCREEN), w = r.right - r.left, hh = r.bottom - r.top, x, y; GetWindowRect(v->h, &n); x = n.left; y = n.top; if (v->max || !v->shown) { x = (cx - w) / 2; y = (cy - hh) / 2; } if (x + w > cx) x = cx - w; if (y + hh > cy) y = cy - hh; if (x < 0) x = 0; if (y < 0) y = 0;          /* (it stays on the screen) */
    v->max = 0; *out = (BYTE)(SetWindowPos(v->h, NULL, x, y, w, hh, SWP_NOZORDER) != 0); }
    return S_OK;
}
static HRESULT WINAPI va_min(WF *t, FSIZE s) { DV->minw = s.w < 192 ? 192 : s.w > 500 ? 500 : (int)s.w; DV->minh = s.h < 48 ? 48 : s.h > 500 ? 500 : (int)s.h; return S_OK; }       /* (Windows takes 500 x 500 at most) */
/* CompactOverlay: a small window (150 to 500 on a side) in the upper right corner that stays above the others */
static HRESULT WINAPI va_vmode(WF *t, int *out) { OUTP(DV->over ? 1 : 0); }
static HRESULT WINAPI va_issup(WF *t, int m, BYTE *out) { (void)t; OUTP((BYTE)(m == 0 || m == 1)); }
static HRESULT WINAPI va_try2(WF *t, int m, void *pref, void **out)
{
    CVIEW *v = DV; WO *p = wo_of(pref); FSIZE s; RECT r, w; BYTE b = (BYTE)(m == 0 || m == 1); if (!out) return E_POINTER; *out = NULL;
    if (m == 1 && !v->over && v->h) {
        s.w = s.h = 0; if (p) wrt_get(p, "CustomSize", &s, 8); if (s.w <= 0 || s.h <= 0) { s.w = 228; s.h = 228; } if (s.w < 150) s.w = 150; if (s.h < 150) s.h = 150; if (s.w > 500) s.w = 500; if (s.h > 500) s.h = 500;
        if (v->full) wd_full(v, 0); GetWindowRect(v->h, &v->wasov); if (IsZoomed(v->h)) { WINDOWPLACEMENT q; q.length = sizeof q; ShowWindow(v->h, SW_RESTORE); if (GetWindowPlacement(v->h, &q)) v->over = 2; } if (!v->over) v->over = 1;
        r.left = r.top = 0; r.right = (int)s.w; r.bottom = (int)s.h; AdjustWindowRect(&r, GetWindowLongA(v->h, GWL_STYLE), FALSE); if (!SystemParametersInfoA(SPI_GETWORKAREA, 0, &w, 0)) { w.left = w.top = 0; w.right = GetSystemMetrics(SM_CXSCREEN); w.bottom = GetSystemMetrics(SM_CYSCREEN); }
        r.right -= r.left; r.bottom -= r.top; if (r.right > w.right - w.left) r.right = w.right - w.left; if (r.bottom > w.bottom - w.top) r.bottom = w.bottom - w.top;
        SetWindowPos(v->h, HWND_TOPMOST, w.right - r.right, w.top, r.right, r.bottom, SWP_SHOWWINDOW);
    } else if (m == 0 && v->over && v->h) {
        int z = v->over == 2; v->over = 0; SetWindowPos(v->h, HWND_NOTOPMOST, v->wasov.left, v->wasov.top, v->wasov.right - v->wasov.left, v->wasov.bottom - v->wasov.top, z ? SWP_NOMOVE | SWP_NOSIZE : 0); if (z) { if (IsZoomed(v->h)) ShowWindow(v->h, SW_RESTORE); ShowWindow(v->h, SW_MAXIMIZE); GetWindowRect(v->h, &r); if (!EqualRect(&r, &v->wasov)) SetWindowPos(v->h, NULL, v->wasov.left, v->wasov.top, v->wasov.right - v->wasov.left, v->wasov.bottom - v->wasov.top, SWP_NOZORDER | SWP_NOACTIVATE); }
    }
    return wa_ready("Boolean", S_OK, &b, out);
}
static HRESULT WINAPI va_try(WF *t, int m, void **out) { return va_try2(t, m, NULL, out); }
static HRESULT WINAPI va_pref(WF *t, int m, void **out) { WO *o; (void)t; (void)m; if (!out) return E_POINTER; *out = NULL; if ((o = wo_new("Windows.UI.ViewManagement.ViewModePreferences")) == NULL) return E_OUTOFMEMORY; return wo_out(o, out); }
static const WM M_VMP[] = { { "CreateDefault", (void *)va_pref }, { NULL, NULL } };
static HRESULT WINAPI va_getwm(WF *t, int *out) { (void)t; OUTP(g_mode); }
static void at_once(void)                                    /* asked for in OnLaunched: the window is there, but nobody has seen it yet */
{
    CVIEW *v = wc_view(); RECT r; int cx = GetSystemMetrics(SM_CXSCREEN), cy = GetSystemMetrics(SM_CYSCREEN); if (g_mode != 1 || g_want.w <= 0 || !v || v->shown || v->full) return;
    r.left = r.top = 0; r.right = (int)g_want.w; r.bottom = (int)g_want.h; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE); r.right -= r.left; r.bottom -= r.top; if (r.right > cx || r.bottom > cy) return;
    v->max = 0; MoveWindow(v->h, (cx - r.right) / 2, (cy - r.bottom) / 2, r.right, r.bottom, FALSE);
}
static HRESULT WINAPI va_setwm(WF *t, int m) { (void)t; g_mode = m; at_once(); return S_OK; }
static HRESULT WINAPI va_getws(WF *t, FSIZE *out) { (void)t; OUTP(g_want); }
static HRESULT WINAPI va_setws(WF *t, FSIZE s) { (void)t; g_want = s; at_once(); return S_OK; }
static HRESULT WINAPI va_state(WF *t, int *out) { CVIEW *v = wc_view(); (void)t; OUTP(v && v->w < v->hh ? 3 : 0); }       /* full-screen portrait, landscape */
static HRESULT WINAPI va_unsnap(WF *t, BYTE *out) { (void)t; OUTP(1); }
static HRESULT WINAPI va_getterm(WF *t, BYTE *out) { (void)t; OUTP(g_term); }
static HRESULT WINAPI va_setterm(WF *t, BYTE b) { (void)t; g_term = b; return S_OK; }
static HRESULT WINAPI va_idfor(WF *t, void *w, int *out) { CVIEW *v = wc_view(); (void)t; (void)w; OUTP(v ? (int)v->tid : 0); }
static const WM M_AV[] = { { "get_Orientation", (void *)va_orient }, { "get_AdjacentToLeftDisplayEdge", (void *)va_edge }, { "get_AdjacentToRightDisplayEdge", (void *)va_edge }, { "get_IsFullScreen", (void *)va_full }, { "get_IsOnLockScreen", (void *)va_no }, { "put_Title", (void *)va_title }, { NULL, NULL } };
static const WM M_AV2[] = { { "get_VisibleBounds", (void *)va_bounds }, { "SetDesiredBoundsMode", (void *)va_setmode }, { "get_DesiredBoundsMode", (void *)va_getmode }, { NULL, NULL } };
static const WM M_AV3[] = { { "get_TitleBar", (void *)va_bar }, { "get_IsFullScreenMode", (void *)va_full }, { "TryEnterFullScreenMode", (void *)va_enter }, { "ExitFullScreenMode", (void *)va_leave }, { "ShowStandardSystemOverlays", (void *)va_nothing }, { "TryResizeView", (void *)va_resize }, { "SetPreferredMinSize", (void *)va_min }, { NULL, NULL } };
static const WM M_AV4[] = { { "get_ViewMode", (void *)va_vmode }, { "IsViewModeSupported", (void *)va_issup }, { "TryEnterViewModeAsync#8", (void *)va_try }, { "TryEnterViewModeAsync#9", (void *)va_try2 }, { NULL, NULL } };
static const WM M_AVS[] = { { "get_Value", (void *)va_state }, { "TryUnsnap", (void *)va_unsnap }, { NULL, NULL } };
static const WM M_AVS2[] = { { "GetForCurrentView", (void *)va_cur }, { "get_TerminateAppOnFinalViewClose", (void *)va_getterm }, { "put_TerminateAppOnFinalViewClose", (void *)va_setterm }, { NULL, NULL } };
static HRESULT WINAPI sw_ok(const WTH *h, DWORD *a) { (void)h; (void)a; return S_OK; }
static const WM M_SW[] = { { "DisableShowingMainViewOnActivation", (void *)sw_ok }, { "DisableSystemViewActivationPolicy", (void *)sw_ok }, { NULL, NULL } };      /* (what is to happen with a second window; there is one) */
static const WM M_AVS3[] = { { "get_PreferredLaunchWindowingMode", (void *)va_getwm }, { "put_PreferredLaunchWindowingMode", (void *)va_setwm }, { "get_PreferredLaunchViewSize", (void *)va_getws }, { "put_PreferredLaunchViewSize", (void *)va_setws }, { NULL, NULL } };
static const WM M_AVF[] = { { "TryUnsnapToFullscreen", (void *)va_unsnap }, { NULL, NULL } };
static const WM M_AVI[] = { { "GetApplicationViewIdForWindow", (void *)va_idfor }, { NULL, NULL } };

/* ---- DisplayInformation, DisplayProperties ---------------------------------------------- */
static int g_rot;
static int orient(void) { return GetSystemMetrics(SM_CXSCREEN) >= GetSystemMetrics(SM_CYSCREEN) ? 1 : 2; }          /* DisplayOrientations: Landscape, Portrait */
static HRESULT WINAPI di_cur(WF *t, void **out)
{
    CVIEW *v = wc_view(); (void)t;
    if (!out) return E_POINTER;
    *out = NULL; if (!v) return wrt_error(0x80070490L, "This thread has no view.");
    if (!v->di) v->di = wo_new("Windows.Graphics.Display.DisplayInformation");
    return wo_give(v->di, out);
}
static HRESULT WINAPI di_orient(WF *t, int *out) { (void)t; OUTP(orient()); }
static HRESULT WINAPI di_scale(WF *t, int *out) { (void)t; OUTP(100); }
static HRESULT WINAPI di_dpi(WF *t, float *out) { (void)t; OUTP(96.0f); }
static HRESULT WINAPI di_ppv(WF *t, double *out) { (void)t; OUTP(1.0); }
static int mm(int horz) { HDC dc = GetDC(NULL); int n = GetDeviceCaps(dc, horz ? HORZSIZE : VERTSIZE); ReleaseDC(NULL, dc); return n; }
static HRESULT WINAPI di_raw(WF *t, float *out) { (void)t; OUTP(0.0f); }                  /* the display did not say (documented so) */
static HRESULT WINAPI di_diag(WF *t, void **out) { (void)t; OUTP(NULL); }                 /* the same */
static HRESULT WINAPI di_wpx(WF *t, DWORD *out) { (void)t; OUTP((DWORD)GetSystemMetrics(SM_CXSCREEN)); }
static HRESULT WINAPI di_hpx(WF *t, DWORD *out) { (void)t; OUTP((DWORD)GetSystemMetrics(SM_CYSCREEN)); }
static HRESULT WINAPI di_getrot(WF *t, int *out) { (void)t; OUTP(g_rot); }
static HRESULT WINAPI di_setrot(WF *t, int r) { (void)t; g_rot = r; return S_OK; }        /* a wish for a screen that is turned: none of these is */
static const WM M_DI[] = { { "get_CurrentOrientation", (void *)di_orient }, { "get_NativeOrientation", (void *)di_orient }, { "get_ResolutionScale", (void *)di_scale }, { "get_LogicalDpi", (void *)di_dpi }, { "get_RawDpiX", (void *)di_raw }, { "get_RawDpiY", (void *)di_raw }, { "get_StereoEnabled", (void *)va_no }, { NULL, NULL } };
static const WM M_DI2[] = { { "get_RawPixelsPerViewPixel", (void *)di_ppv }, { NULL, NULL } };
static const WM M_DI3[] = { { "get_DiagonalSizeInInches", (void *)di_diag }, { NULL, NULL } };
static const WM M_DI4[] = { { "get_ScreenWidthInRawPixels", (void *)di_wpx }, { "get_ScreenHeightInRawPixels", (void *)di_hpx }, { NULL, NULL } };
static const WM M_DIS[] = { { "GetForCurrentView", (void *)di_cur }, { "get_AutoRotationPreferences", (void *)di_getrot }, { "put_AutoRotationPreferences", (void *)di_setrot }, { NULL, NULL } };
static const WM M_DPS[] = { { "get_CurrentOrientation", (void *)di_orient }, { "get_NativeOrientation", (void *)di_orient }, { "get_AutoRotationPreferences", (void *)di_getrot }, { "put_AutoRotationPreferences", (void *)di_setrot }, { "get_ResolutionScale", (void *)di_scale }, { "get_LogicalDpi", (void *)di_dpi }, { "get_StereoEnabled", (void *)va_no }, { NULL, NULL } };

/* ---- UISettings ------------------------------------------------------------------------------ */
typedef struct { BYTE a, r, g, b; } COLR;
static COLR sysc(int i) { COLORREF c = GetSysColor(i); COLR r; r.a = 255; r.r = GetRValue(c); r.g = GetGValue(c); r.b = GetBValue(c); return r; }
static HRESULT WINAPI us_hand(WF *t, int *out) { (void)t; OUTP(1); }
static HRESULT WINAPI us_cursor(WF *t, FSIZE *out) { FSIZE s; (void)t; s.w = (float)GetSystemMetrics(SM_CXCURSOR); s.h = (float)GetSystemMetrics(SM_CYCURSOR); OUTP(s); }
static HRESULT WINAPI us_bar(WF *t, FSIZE *out) { FSIZE s; (void)t; s.w = (float)GetSystemMetrics(SM_CXVSCROLL); s.h = (float)GetSystemMetrics(SM_CYHSCROLL); OUTP(s); }
static HRESULT WINAPI us_msg(WF *t, DWORD *out) { (void)t; OUTP(5); }
static HRESULT WINAPI us_anim(WF *t, BYTE *out) { (void)t; OUTP(0); }
static HRESULT WINAPI us_blink(WF *t, DWORD *out) { (void)t; OUTP(GetCaretBlinkTime()); }
static HRESULT WINAPI us_caret(WF *t, DWORD *out) { (void)t; OUTP(1); }
static HRESULT WINAPI us_dbl(WF *t, DWORD *out) { (void)t; OUTP(GetDoubleClickTime()); }
static HRESULT WINAPI us_hover(WF *t, DWORD *out) { (void)t; OUTP(400); }
static HRESULT WINAPI us_elem(WF *t, int e, COLR *out)
{ static const BYTE m[] = { COLOR_ACTIVECAPTION, COLOR_BACKGROUND, COLOR_BTNFACE, COLOR_BTNTEXT, COLOR_CAPTIONTEXT, COLOR_GRAYTEXT, COLOR_HIGHLIGHT, COLOR_HIGHLIGHTTEXT, COLOR_HIGHLIGHT, COLOR_INACTIVECAPTION, COLOR_INACTIVECAPTIONTEXT, COLOR_WINDOW, COLOR_WINDOWTEXT }; (void)t; if (e < 0 || e > 12) return E_INVALIDARG; OUTP(sysc(m[e])); }
static HRESULT WINAPI us_scale(WF *t, double *out) { (void)t; OUTP(1.0); }
static HRESULT WINAPI us_colour(WF *t, int e, COLR *out)     /* UIColorType: background, foreground, then the accent colour, three darker and three lighter ones */
{
    static const DWORD ac[] = { 0x001A68, 0x003E92, 0x0067C0, 0x0078D4, 0x0091F8, 0x4CC2FF, 0x99EBFF }; COLR c; DWORD v; (void)t;
    if (e < 0 || e > 9) return E_INVALIDARG;
    c.a = 255; v = e == 0 ? 0xFFFFFF : e == 1 ? 0 : e == 9 ? 0xFFFFFF : ac[e - 2]; c.r = (BYTE)(v >> 16); c.g = (BYTE)(v >> 8); c.b = (BYTE)v;
    OUTP(c);
}
static HRESULT WINAPI us_yes(WF *t, BYTE *out) { (void)t; OUTP(1); }
static const WM M_US[] = { { "get_HandPreference", (void *)us_hand }, { "get_CursorSize", (void *)us_cursor }, { "get_ScrollBarSize", (void *)us_bar }, { "get_ScrollBarArrowSize", (void *)us_bar }, { "get_ScrollBarThumbBoxSize", (void *)us_bar }, { "get_MessageDuration", (void *)us_msg }, { "get_AnimationsEnabled", (void *)us_anim },
    { "get_CaretBrowsingEnabled", (void *)va_no }, { "get_CaretBlinkRate", (void *)us_blink }, { "get_CaretWidth", (void *)us_caret }, { "get_DoubleClickTime", (void *)us_dbl }, { "get_MouseHoverTime", (void *)us_hover }, { "UIElementColor", (void *)us_elem }, { NULL, NULL } };
static const WM M_US2[] = { { "get_TextScaleFactor", (void *)us_scale }, { NULL, NULL } };
static const WM M_US3[] = { { "GetColorValue", (void *)us_colour }, { NULL, NULL } };
static const WM M_US4[] = { { "get_AdvancedEffectsEnabled", (void *)va_no }, { NULL, NULL } };
static const WM M_US5[] = { { "get_AutoHideScrollBars", (void *)us_yes }, { NULL, NULL } };
static HRESULT WINAPI as_name(WF *t, HS *out) { (void)t; OUTP(hs_a("Default")); }
static const WM M_AS[] = { { "get_HighContrast", (void *)va_no }, { "get_HighContrastScheme", (void *)as_name }, { NULL, NULL } };

/* ---- one object for each view, whose events a program listens to: they never happen here ---------------- */
static HRESULT WINAPI one_of(WF *t, void **out)              /* GetForCurrentView of several classes */
{
    WO *o;
    if (!out) return E_POINTER;
    if (!wrt_prop(t->o, "*view") && (o = wo_new(NM(t->o->c->name))) != NULL) { o->bag = 1; wrt_put_own(t->o, "*view", o); }
    if ((*out = wrt_get_o(t->o, "*view")) == NULL) return E_OUTOFMEMORY;
    ADDREF(*out);
    return S_OK;
}
static HRESULT WINAPI ip_rect(WF *t, FRECT *out) { FRECT r; (void)t; memset(&r, 0, sizeof r); OUTP(r); }
static HRESULT WINAPI ip_try(WF *t, BYTE *out) { (void)t; OUTP(0); }                      /* there is no keyboard on the screen */
static const WM M_ONE[] = { { "GetForCurrentView", (void *)one_of }, { NULL, NULL } };
static HRESULT WINAPI pv_one(WF *t, void **out)              /* what a touch leaves on the screen: there is none, the settings are kept */
{ BYTE y = 1; int first = !wrt_prop(t->o, "*view"); HRESULT hr = one_of(t, out); WO *o = wo_of(wrt_get_o(t->o, "*view")); if (first && o) { wrt_put(o, "IsContactFeedbackEnabled", 'b', &y, 1); wrt_put(o, "IsBarrelButtonFeedbackEnabled", 'b', &y, 1); } return hr; }
static const WM M_PVS[] = { { "GetForCurrentView", (void *)pv_one }, { NULL, NULL } };
static const WM M_IP[] = { { "get_OccludedRect", (void *)ip_rect }, { NULL, NULL } };
static const WM M_IP2[] = { { "TryShow", (void *)ip_try }, { "TryHide", (void *)ip_try }, { NULL, NULL } };
static HRESULT WINAPI cap_mouse(WF *t, int *out) { (void)t; OUTP(GetSystemMetrics(SM_MOUSEPRESENT) != 0); }
static HRESULT WINAPI cap_one(WF *t, int *out) { (void)t; OUTP(1); }
static HRESULT WINAPI cap_btn(WF *t, DWORD *out) { (void)t; OUTP((DWORD)GetSystemMetrics(SM_CMOUSEBUTTONS)); }
static HRESULT WINAPI cap_zero(WF *t, int *out) { (void)t; OUTP(0); }
static const WM M_MC[] = { { "get_MousePresent", (void *)cap_mouse }, { "get_VerticalWheelPresent", (void *)cap_mouse }, { "get_HorizontalWheelPresent", (void *)cap_zero }, { "get_SwapButtons", (void *)cap_zero }, { "get_NumberOfButtons", (void *)cap_btn }, { NULL, NULL } };
static const WM M_KC[] = { { "get_KeyboardPresent", (void *)cap_one }, { NULL, NULL } };
static const WM M_TC[] = { { "*", (void *)cap_zero }, { NULL, NULL } };

/* ---- the program's own pictures ------------------------------------------------------------------------------ */
HICON wd_icon(void)                                          /* the one REXLDR made from the package's logo */
{
    char p[MAX_PATH]; const WPK *k = wrt_package();
    if (!k->have) return NULL;
    lstrcpyA(p, k->dir); lstrcatA(p, "\\REXAPPX.ICO");
    return ExtractIconA(wrt_inst, p, 0) > (HICON)1 ? ExtractIconA(wrt_inst, p, 0) : NULL;
}
void wd_splashrect(CVIEW *v, FRECT *r) { r->w = 620; r->h = 300; r->x = (v->w - r->w) / 2; r->y = (v->hh - r->h) / 2; }
void wd_splash(CVIEW *v, HDC dc) { (void)v; (void)dc; }

const WI wrt_i_disp[] = {
    { "Windows.UI.ViewManagement.IViewModePreferencesStatics", M_VMP, 0 },
    { "Windows.UI.ViewManagement.IApplicationView", M_AV, 0 }, { "Windows.UI.ViewManagement.IApplicationView2", M_AV2, 0 }, { "Windows.UI.ViewManagement.IApplicationView3", M_AV3, 0 }, { "Windows.UI.ViewManagement.IApplicationView4", M_AV4, 0 }, { "Windows.UI.ViewManagement.IApplicationViewStatics", M_AVS, 0 }, { "Windows.UI.ViewManagement.IApplicationViewStatics2", M_AVS2, 0 },
    { "Windows.UI.ViewManagement.IApplicationViewSwitcherStatics*", M_SW, 1 },
    { "Windows.UI.ViewManagement.IApplicationViewStatics3", M_AVS3, 0 }, { "Windows.UI.ViewManagement.IApplicationViewFullscreenStatics", M_AVF, 0 }, { "Windows.UI.ViewManagement.IApplicationViewInteropStatics", M_AVI, 0 },
    { "Windows.Graphics.Display.IDisplayInformation", M_DI, 0 }, { "Windows.Graphics.Display.IDisplayInformation2", M_DI2, 0 }, { "Windows.Graphics.Display.IDisplayInformation3", M_DI3, 0 }, { "Windows.Graphics.Display.IDisplayInformation4", M_DI4, 0 }, { "Windows.Graphics.Display.IDisplayInformationStatics", M_DIS, 0 }, { "Windows.Graphics.Display.IDisplayPropertiesStatics", M_DPS, 0 },
    { "Windows.UI.ViewManagement.IUISettings", M_US, 0 }, { "Windows.UI.ViewManagement.IUISettings2", M_US2, 0 }, { "Windows.UI.ViewManagement.IUISettings3", M_US3, 0 }, { "Windows.UI.ViewManagement.IUISettings4", M_US4, 0 }, { "Windows.UI.ViewManagement.IUISettings5", M_US5, 0 }, { "Windows.UI.ViewManagement.IAccessibilitySettings", M_AS, 0 },
    { "Windows.UI.Core.ISystemNavigationManagerStatics", M_ONE, 0 }, { "Windows.UI.Input.IPointerVisualizationSettingsStatics", M_PVS, 0 }, { "Windows.UI.ViewManagement.IInputPaneStatics", M_ONE, 0 }, { "Windows.UI.ViewManagement.IInputPane", M_IP, 0 }, { "Windows.UI.ViewManagement.IInputPane2", M_IP2, 0 }, { "Windows.UI.Input.IEdgeGestureStatics", M_ONE, 0 }, { "Windows.UI.ApplicationSettings.ISettingsPaneStatics", M_ONE, 0 },
    { "Windows.ApplicationModel.DataTransfer.IDataTransferManagerStatics", M_ONE, 0 }, { "Windows.ApplicationModel.Search.ISearchPaneStatics", M_ONE, 0 },
    { "Windows.Devices.Input.IMouseCapabilities", M_MC, 0 }, { "Windows.Devices.Input.IKeyboardCapabilities", M_KC, 0 }, { "Windows.Devices.Input.ITouchCapabilities", M_TC, 0 }, { "Windows.Devices.Input.IMouseDeviceStatics", M_ONE, 0 }, { NULL, NULL, 0 } };
const WC wrt_c_disp[] = { { "Windows.UI.ViewManagement.ViewModePreferences", NULL, 1 }, { NULL, NULL, 0 } };
