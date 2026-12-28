/*
 * rexprog.h - RetroExtender's progress window
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXLDR prepares a program before its first start, REXSETUP copies and
 * prepares a whole package.  Both take minutes on a slow machine, and on
 * Windows 95 (measured: Setup six minutes, the first start of 7-Zip four)
 * nothing at all was on the screen meanwhile.  This is one small window with a
 * line that says what is done, one that names the file, and a bar.  Only
 * USER32 and GDI32 of Windows NT 3.1; no common controls.
 *
 *   rexg_begin(title, line, note)   what is going on; nothing is shown yet
 *   rexg_file(name)                 the file it is at
 *   rexg_pos(done, total)           the bar (total 0: no bar)
 *   rexg_end()                      gone
 *   rexg_again()                    back after a question (rexg_end before it)
 *
 * The window comes up REXG_WAIT ms after rexg_begin: what is done in a moment
 * does not flash.  Included by one source file of a program.
 */
#ifndef REXPROG_H
#define REXPROG_H
#include <windows.h>
#include "rexlegacy.h"

#define REXG_WAIT 1500
static struct {
    HWND w; int on, pc, lh, quiet; DWORD t0; HFONT f;    /* quiet: the window in front stays in front */
    char title[64], line[160], note[120], file[120];
} rexg;
static void (*rexg_hook)(int what);                      /* another window shows it (rexwiz.h) */

static void rexg_text(HDC dc, int row, const char *s)
{
    RECT c, r; int n = lstrlenA(s);
    GetClientRect(rexg.w, &c);
    r.left = 12; r.right = c.right - 12; r.top = 10 + row * rexg.lh; r.bottom = r.top + rexg.lh;
    ExtTextOutA(dc, r.left, r.top, ETO_OPAQUE | ETO_CLIPPED, &r, s, (UINT)n, NULL);
}
static void rexg_bar(HDC dc)
{
    RECT c, r, f; HBRUSH b;
    GetClientRect(rexg.w, &c);
    r.left = 12; r.right = c.right - 12; r.top = 10 + 4 * rexg.lh + rexg.lh / 3; r.bottom = r.top + rexg.lh;
    if (rexg.pc < 0) { b = CreateSolidBrush(GetBkColor(dc)); if (b) { FillRect(dc, &r, b); DeleteObject(b); } return; }
    b = CreateSolidBrush(GetSysColor(COLOR_BTNSHADOW));
    if (b) { FrameRect(dc, &r, b); DeleteObject(b); }
    InflateRect(&r, -1, -1);
    f = r; f.right = f.left + MulDiv(r.right - r.left, rexg.pc, 100);
    b = CreateSolidBrush(GetSysColor(COLOR_HIGHLIGHT));
    if (b) { FillRect(dc, &f, b); DeleteObject(b); }
    r.left = f.right;
    b = CreateSolidBrush(GetSysColor(COLOR_WINDOW));
    if (b) { FillRect(dc, &r, b); DeleteObject(b); }
}
static void rexg_draw(HDC dc, int what)                  /* what: 1 = the lines above, 2 = the file, 4 = the bar */
{
    HFONT o = (HFONT)SelectObject(dc, rexg.f);
    int nt3 = LOBYTE(LOWORD(GetVersion())) < 4;
    SetBkColor(dc, GetSysColor(nt3 ? COLOR_WINDOW : COLOR_BTNFACE));
    SetTextColor(dc, GetSysColor(nt3 ? COLOR_WINDOWTEXT : COLOR_BTNTEXT));
    if (what & 1) { rexg_text(dc, 0, rexg.line); rexg_text(dc, 1, rexg.note); }
    if (what & 2) rexg_text(dc, 3, rexg.file);
    if (what & 4) rexg_bar(dc);
    SelectObject(dc, o);
}
static LRESULT CALLBACK rexg_proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    PAINTSTRUCT ps;
    if (m == WM_PAINT) { BeginPaint(w, &ps); if (w == rexg.w) rexg_draw(ps.hdc, 7); EndPaint(w, &ps); return 0; }
    if (m == WM_CLOSE) return 0;                         /* (it goes when the work is done) */
    return DefWindowProcA(w, m, wp, lp);
}
static void rexg_pump(void)
{
    MSG m; int i;
    for (i = 0; i < 20 && PeekMessageA(&m, NULL, 0, 0, PM_REMOVE); i++) { TranslateMessage(&m); DispatchMessageA(&m); }
}
static void rexg_show(void)
{
    WNDCLASSA wc; HDC dc; HFONT o; TEXTMETRICA tm; RECT r; int w, h, sw, sh, nt3 = LOBYTE(LOWORD(GetVersion())) < 4; SIZE z;
    HINSTANCE inst = GetModuleHandleA(NULL);
    rexg.f = (HFONT)GetStockObject(ANSI_VAR_FONT);
    dc = GetDC(NULL); if (!dc) return;
    o = (HFONT)SelectObject(dc, rexg.f); GetTextMetricsA(dc, &tm);
    w = 46 * tm.tmAveCharWidth;
    if (GetTextExtentPointA(dc, rexg.line, lstrlenA(rexg.line), &z) && z.cx > w) w = z.cx;
    SelectObject(dc, o); ReleaseDC(NULL, dc);
    rexg.lh = tm.tmHeight + tm.tmExternalLeading + 1;
    sw = GetSystemMetrics(SM_CXSCREEN); sh = GetSystemMetrics(SM_CYSCREEN);
    if (w > sw - 60) w = sw - 60;
    r.left = r.top = 0; r.right = w + 24; r.bottom = 20 + 6 * rexg.lh;
    AdjustWindowRect(&r, WS_POPUP | WS_CAPTION | WS_DLGFRAME, FALSE);
    w = r.right - r.left; h = r.bottom - r.top;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = rexg_proc; wc.hInstance = inst; wc.lpszClassName = "RexProgress";
    wc.hCursor = LoadCursorA(NULL, IDC_WAIT); wc.hIcon = LoadIconA(inst, MAKEINTRESOURCEA(1));
    wc.hbrBackground = (HBRUSH)(ULONG_PTR)((nt3 ? COLOR_WINDOW : COLOR_BTNFACE) + 1);
    RegisterClassA(&wc);
    rexg.w = CreateWindowA("RexProgress", rexg.title, WS_POPUP | WS_CAPTION | WS_DLGFRAME, (sw - w) / 2, (sh - h) / 2, w, h, NULL, NULL, inst, NULL);
    if (!rexg.w) return;
    if (rexg.quiet) ShowWindow(rexg.w, SW_SHOWNOACTIVATE);
    else { ShowWindow(rexg.w, SW_SHOWNORMAL); SetForegroundWindow(rexg.w); }
    UpdateWindow(rexg.w);
}
static void rexg_step(int what)
{
    HDC dc;
    if (!rexg.on) return;
    if (rexg_hook) { rexg_hook(what); rexg_pump(); return; }
    if (!rexg.w) {
        if (GetTickCount() - rexg.t0 < REXG_WAIT) return;
        rexg_show();
        if (!rexg.w) { rexg.on = 0; return; }            /* (no desktop: go on without) */
    } else if (what && (dc = GetDC(rexg.w)) != NULL) { rexg_draw(dc, what); ReleaseDC(rexg.w, dc); }
    rexg_pump();
}
static void rexg_begin(const char *title, const char *line, const char *note)
{
    if (!rexg.on) { rexg.t0 = GetTickCount(); rexg.w = NULL; rexg.file[0] = 0; rexg.pc = -1; }
    rexg.on = 1;
    rexl_strcpyn(rexg.title, title, sizeof rexg.title); rexl_strcpyn(rexg.line, line, sizeof rexg.line); rexl_strcpyn(rexg.note, note, sizeof rexg.note);
    if (rexg.w) SetWindowTextA(rexg.w, rexg.title);
    rexg_step(1);
}
static void rexg_file(const char *name)
{
    if (!rexg.on || !lstrcmpA(name, rexg.file)) { rexg_step(0); return; }
    rexl_strcpyn(rexg.file, name, sizeof rexg.file);
    rexg_step(2);
}
static void rexg_pos(long done, long total)
{
    int pc = total > 0 ? (int)((double)(done < 0 ? 0 : done > total ? total : done) * 100.0 / total) : -1, old = rexg.pc;
    if (!rexg.on) return;
    rexg.pc = pc;
    rexg_step(pc != old ? 4 : 0);
}
static void rexg_end(void)
{
    if (rexg.w) { DestroyWindow(rexg.w); rexg.w = NULL; rexg_pump(); }
    rexg.on = 0;
}
static void rexg_again(void) { if (rexg.line[0]) { rexg.on = 1; rexg.t0 = GetTickCount(); } }
#endif
