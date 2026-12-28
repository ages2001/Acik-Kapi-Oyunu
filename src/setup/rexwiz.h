/*
 * rexwiz.h - the window of REXSETUP and REXUNINS: pages with Back, Next, Cancel
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The first and the last page have a coloured picture at the left, the others
 * a white head with title and line; everything is drawn with what USER32 and
 * GDI32 of Windows NT 3.1 have: no common controls, no dialog templates, no
 * bitmap files.  Included by one source file of a program.
 *
 *   wiz_open(title)                       the window; 0 = no desktop to show it on
 *   wiz_page(kind, title, text)           a new empty page (WIZ_COVER / WIZ_INNER)
 *   wiz_ctl(class, text, style, id, x, y, w, h)     a control of it, in pixels at 96 dpi
 *   wiz_buttons(back, next, cancel)       their texts; NULL = grey, "" = not there
 *   wiz_run(cb)                           until a button: 1 next, -1 back, 0 cancel
 *   wiz_progress(title)                   the page rexg_begin ... rexg_end write to
 *   wiz_close()
 */
#ifndef REXWIZ_H
#define REXWIZ_H
#include <windows.h>
#include "rexprog.h"

#define WIZ_COVER 0
#define WIZ_INNER 1
#define WIZ_W 503
#define WIZ_H 348
#define WIZ_BANNER 156
#define WIZ_HEAD 56
#define WIZ_FOOT 300
#define WIZ_BACK 3024
#define WIZ_FIRST 100                    /* ids of a page's own controls: from here on */
typedef int (*wiz_cb)(int id, int code);        /* a control of the page says something: 1 = done with it */
static struct {
    HWND w, back, next, cancel; HFONT f, fb, fh; int dpi, kind, ret, busy, warn; wiz_cb cb;
    char title[96], text[1400]; COLORREF face;
} wiz;
#define WS_(v) MulDiv((v), wiz.dpi, 96)

static HFONT wiz_font(int pt, int bold)
{
    return CreateFontA(-MulDiv(pt, wiz.dpi, 72), 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, FF_SWISS | VARIABLE_PITCH, "MS Sans Serif");
}
static void wiz_fill(HDC dc, int l, int t, int r, int b, COLORREF c)
{
    RECT x; HBRUSH h = CreateSolidBrush(c);
    x.left = l; x.top = t; x.right = r; x.bottom = b;
    if (h) { FillRect(dc, &x, h); DeleteObject(h); }
}
static void wiz_print(HDC dc, HFONT f, COLORREF c, const char *s, int l, int t, int r, int b, UINT how)
{
    RECT x; HFONT o = (HFONT)SelectObject(dc, f);
    x.left = l; x.top = t; x.right = r; x.bottom = b;
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, c);
    DrawTextA(dc, s, -1, &x, how | DT_NOPREFIX);
    SelectObject(dc, o);
}
/* a computer's screen, the size of the space it gets */
static void wiz_monitor(HDC dc, int x, int y, int w)
{
    int h = w * 3 / 4, e = w / 14 + 1; HFONT f;
    wiz_fill(dc, x + e, y + e, x + w + e, y + h + e, RGB(0, 0, 64));                   /* shadow */
    wiz_fill(dc, x, y, x + w, y + h, RGB(192, 192, 192));
    wiz_fill(dc, x, y, x + w, y + 1, RGB(255, 255, 255)); wiz_fill(dc, x, y, x + 1, y + h, RGB(255, 255, 255));
    wiz_fill(dc, x + w - 1, y, x + w, y + h, RGB(128, 128, 128)); wiz_fill(dc, x, y + h - 1, x + w, y + h, RGB(128, 128, 128));
    wiz_fill(dc, x + e, y + e, x + w - e, y + h - e * 3 / 2, RGB(0, 128, 128));
    wiz_fill(dc, x + e, y + e, x + w - e, y + e + h / 8, RGB(0, 0, 128));
    wiz_fill(dc, x + w / 3, y + h, x + w - w / 3, y + h + e, RGB(128, 128, 128));
    wiz_fill(dc, x + w / 5, y + h + e, x + w - w / 5, y + h + 2 * e, RGB(192, 192, 192));
    if (w < 60) return;
    f = CreateFontA(-h * 2 / 5, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, FF_SWISS | VARIABLE_PITCH, "Arial");
    if (f) { wiz_print(dc, f, RGB(255, 255, 255), "REX", x, y + e + h / 8, x + w, y + h - e, DT_CENTER | DT_VCENTER | DT_SINGLELINE); DeleteObject(f); }
}
static void wiz_paint(HDC dc)
{
    RECT c; int i, n = 48, foot = WS_(WIZ_FOOT), few = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES) <= 4;
    COLORREF tx = GetSysColor(COLOR_BTNTEXT);
    GetClientRect(wiz.w, &c);
    if (wiz.kind == WIZ_COVER) {
        int bw = WS_(WIZ_BANNER);
        if (few) wiz_fill(dc, 0, 0, bw, foot, RGB(0, 0, 128));
        else for (i = 0; i < n; i++)                                 /* dark blue to teal */
            wiz_fill(dc, 0, foot * i / n, bw, foot * (i + 1) / n, wiz.warn ? RGB(110 - i, 8, 24 + i / 2) : RGB(0, 8 + 110 * i / n, 90 + 38 * i / n));
        wiz_monitor(dc, WS_(28), WS_(44), WS_(96));
        wiz_print(dc, wiz.fb, RGB(255, 255, 255), "RetroExtender", 0, WS_(144), bw, WS_(164), DT_CENTER | DT_SINGLELINE);
        wiz_print(dc, wiz.f, RGB(192, 224, 224), "Retro Driver Consortium", 0, foot - WS_(26), bw, foot, DT_CENTER | DT_SINGLELINE);
        wiz_fill(dc, bw, 0, c.right, foot, wiz.face);
        wiz_print(dc, wiz.fh, tx, wiz.title, bw + WS_(18), WS_(16), c.right - WS_(14), WS_(66), DT_WORDBREAK);
        wiz_print(dc, wiz.f, tx, wiz.text, bw + WS_(18), WS_(72), c.right - WS_(14), foot - WS_(4), DT_WORDBREAK | DT_EXPANDTABS);
    } else {
        int hh = WS_(WIZ_HEAD);
        wiz_fill(dc, 0, 0, c.right, hh, RGB(255, 255, 255));
        wiz_print(dc, wiz.fb, RGB(0, 0, 0), wiz.title, WS_(16), WS_(9), c.right - WS_(60), WS_(26), DT_SINGLELINE);
        wiz_print(dc, wiz.f, RGB(0, 0, 0), wiz.text, WS_(30), WS_(25), c.right - WS_(60), hh - 1, DT_WORDBREAK);
        wiz_monitor(dc, c.right - WS_(48), WS_(10), WS_(36));
        wiz_fill(dc, 0, hh, c.right, hh + 1, GetSysColor(COLOR_BTNSHADOW)); wiz_fill(dc, 0, hh + 1, c.right, hh + 2, RGB(255, 255, 255));
        wiz_fill(dc, 0, hh + 2, c.right, foot, wiz.face);
    }
    wiz_fill(dc, 0, foot, c.right, foot + 1, GetSysColor(COLOR_BTNSHADOW)); wiz_fill(dc, 0, foot + 1, c.right, foot + 2, RGB(255, 255, 255));
    wiz_fill(dc, 0, foot + 2, c.right, c.bottom, wiz.face);
}
static void wiz_bar(HDC dc);
static LRESULT CALLBACK wiz_proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    PAINTSTRUCT ps; static HBRUSH br;
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT:
        BeginPaint(w, &ps); if (w == wiz.w) { wiz_paint(ps.hdc); if (wiz.busy) wiz_bar(ps.hdc); } EndPaint(w, &ps); return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN:
        if (!br) br = CreateSolidBrush(wiz.face);
        SetBkColor((HDC)wp, wiz.face); SetTextColor((HDC)wp, GetSysColor(COLOR_BTNTEXT)); return (LRESULT)(ULONG_PTR)br;
    case DM_GETDEFID: return MAKELONG(IDOK, DC_HASDEFID);
    case WM_SETCURSOR: if (wiz.busy && LOWORD(lp) == HTCLIENT) { SetCursor(LoadCursorA(NULL, IDC_WAIT)); return 1; } break;
    case WM_CLOSE: if (!wiz.busy && IsWindowEnabled(wiz.cancel)) wiz.ret = 0; else MessageBeep(0); return 0;
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (wiz.busy) return 0;
        if (id >= WIZ_FIRST && id != WIZ_BACK) { if (wiz.cb) wiz.cb(id, code); return 0; }
        if (code != BN_CLICKED) return 0;
        if (id == IDOK && IsWindowEnabled(wiz.next)) wiz.ret = 1;
        else if (id == WIZ_BACK && IsWindowEnabled(wiz.back)) wiz.ret = -1;
        else if (id == IDCANCEL && IsWindowEnabled(wiz.cancel)) wiz.ret = 0;
        return 0; }
    }
    return DefWindowProcA(w, m, wp, lp);
}
static HWND wiz_make(const char *cls, const char *text, DWORD style, int id, int x, int y, int w, int h)
{
    HWND c = CreateWindowA(cls, text, WS_CHILD | WS_VISIBLE | style, WS_(x), WS_(y), WS_(w), WS_(h), wiz.w, (HMENU)(ULONG_PTR)id, GetModuleHandleA(NULL), NULL);
    if (c) SendMessageA(c, WM_SETFONT, (WPARAM)wiz.f, 0);
    return c;
}
#define wiz_ctl wiz_make
static int wiz_open(const char *title)
{
    WNDCLASSA wc; RECT r; HDC dc = GetDC(NULL); int w, h; HINSTANCE inst = GetModuleHandleA(NULL);
    if (wiz.w) return 1;
    if (!dc) return 0;
    wiz.dpi = GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(NULL, dc);
    if (wiz.dpi < 96 || MulDiv(WIZ_H, wiz.dpi, 96) + 40 > GetSystemMetrics(SM_CYSCREEN)) wiz.dpi = 96;
    wiz.face = GetSysColor(COLOR_BTNFACE);
    if (!wiz.f) { wiz.f = wiz_font(8, 0); wiz.fb = wiz_font(8, 1); wiz.fh = wiz_font(12, 1); }
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = wiz_proc; wc.hInstance = inst; wc.lpszClassName = "RexWizard";
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW); wc.hIcon = LoadIconA(inst, MAKEINTRESOURCEA(1));
    RegisterClassA(&wc);
    r.left = r.top = 0; r.right = WS_(WIZ_W); r.bottom = WS_(WIZ_H);
    AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    w = r.right - r.left; h = r.bottom - r.top;
    wiz.w = CreateWindowA("RexWizard", title, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
                          (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - h) / 2, w, h, NULL, NULL, inst, NULL);
    if (!wiz.w) return 0;
    wiz.back = wiz_make("BUTTON", "< &Back", WS_TABSTOP | BS_PUSHBUTTON, WIZ_BACK, 252, 313, 75, 23);
    wiz.next = wiz_make("BUTTON", "&Next >", WS_TABSTOP | BS_DEFPUSHBUTTON, IDOK, 327, 313, 75, 23);
    wiz.cancel = wiz_make("BUTTON", "Cancel", WS_TABSTOP | BS_PUSHBUTTON, IDCANCEL, 414, 313, 75, 23);
    return 1;
}
static void wiz_page(int kind, const char *title, const char *text)
{
    HWND c, n;
    for (c = GetWindow(wiz.w, GW_CHILD); c; c = n) {
        n = GetWindow(c, GW_HWNDNEXT);
        if (c != wiz.back && c != wiz.next && c != wiz.cancel) DestroyWindow(c);
    }
    wiz.kind = kind; wiz.cb = NULL; wiz.busy = 0;
    rexl_strcpyn(wiz.title, title, sizeof wiz.title); rexl_strcpyn(wiz.text, text, sizeof wiz.text);
}
static void wiz_button(HWND b, const char *t)
{
    if (!t) { EnableWindow(b, FALSE); ShowWindow(b, SW_SHOWNA); return; }
    if (!*t) { ShowWindow(b, SW_HIDE); EnableWindow(b, FALSE); return; }
    SetWindowTextA(b, t); EnableWindow(b, TRUE); ShowWindow(b, SW_SHOWNA);
}
static void wiz_buttons(const char *back, const char *next, const char *cancel)
{
    wiz_button(wiz.back, back); wiz_button(wiz.next, next); wiz_button(wiz.cancel, cancel);
}
static void wiz_show(void)
{
    InvalidateRect(wiz.w, NULL, FALSE);
    if (!IsWindowVisible(wiz.w)) { ShowWindow(wiz.w, SW_SHOWNORMAL); SetForegroundWindow(wiz.w); }
    UpdateWindow(wiz.w);
}
/* focus: the control the page starts with; NULL = Next */
static int wiz_run(HWND focus, wiz_cb cb)
{
    MSG m;
    wiz.cb = cb; wiz.ret = 2; wiz_show();
    SetFocus(focus ? focus : IsWindowEnabled(wiz.next) ? wiz.next : wiz.cancel);
    while (wiz.ret == 2 && GetMessageA(&m, NULL, 0, 0) > 0)
        if (!IsDialogMessageA(wiz.w, &m)) { TranslateMessage(&m); DispatchMessageA(&m); }
    wiz.cb = NULL;
    return wiz.ret == 2 ? 0 : wiz.ret;
}
/* the working page: line, file and bar of rexprog.h */
static void wiz_line(HDC dc, HFONT f, int y, const char *s)
{
    RECT r; HFONT o = (HFONT)SelectObject(dc, f); 
    r.left = WS_(24); r.right = WS_(WIZ_W - 24); r.top = WS_(y); r.bottom = WS_(y + 16);
    SetBkMode(dc, OPAQUE); SetBkColor(dc, wiz.face); SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    ExtTextOutA(dc, r.left, r.top, ETO_OPAQUE | ETO_CLIPPED, &r, s, (UINT)lstrlenA(s), NULL);
    SelectObject(dc, o);
}
static void wiz_bar(HDC dc)
{
    int l = WS_(24), r = WS_(WIZ_W - 24), t = WS_(148), b = WS_(166), n, i, cw = WS_(10), full; char pc[16];
    wiz_line(dc, wiz.f, 86, rexg.line); wiz_line(dc, wiz.f, 104, rexg.note); wiz_line(dc, wiz.f, 126, rexg.file);
    if (rexg.pc < 0) { wiz_fill(dc, l, t, r, b, wiz.face); wiz_line(dc, wiz.f, 172, ""); return; }
    wiz_fill(dc, l, t, r, t + 1, GetSysColor(COLOR_BTNSHADOW)); wiz_fill(dc, l, t, l + 1, b, GetSysColor(COLOR_BTNSHADOW));
    wiz_fill(dc, l, b - 1, r, b, RGB(255, 255, 255)); wiz_fill(dc, r - 1, t, r, b, RGB(255, 255, 255));
    l += 3; r -= 3; t += 3; b -= 3;
    full = (r - l) / cw; n = (full * rexg.pc + 99) / 100;                       /* blocks */
    for (i = 0; i < full; i++) { int x = l + i * cw; wiz_fill(dc, x, t, x + cw - 2, b, i < n ? RGB(0, 0, 128) : wiz.face); wiz_fill(dc, x + cw - 2, t, x + cw, b, wiz.face); }
    wsprintfA(pc, "%d %%", rexg.pc); wiz_line(dc, wiz.f, 172, pc);
}
static void wiz_hook(int what)
{
    HDC dc;
    if (what && wiz.w && wiz.busy && (dc = GetDC(wiz.w)) != NULL) { wiz_bar(dc); ReleaseDC(wiz.w, dc); }
}
static void wiz_progress(const char *title, const char *text)
{
    wiz_page(WIZ_INNER, title, text);
    wiz_buttons(NULL, NULL, NULL);
    wiz.busy = 1; rexg.line[0] = rexg.note[0] = rexg.file[0] = 0; rexg.pc = -1; rexg_hook = wiz_hook;
    wiz_show();
}
static void wiz_close(void)
{
    rexg_hook = NULL;
    if (wiz.w) { HWND w = wiz.w; wiz.w = NULL; DestroyWindow(w); rexg_pump(); }
}
#endif
