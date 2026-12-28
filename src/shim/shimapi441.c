/*
 * shimapi441.c - RetroExtender shim, batch 441: command links and split
 *                buttons before Windows Vista
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Common controls 6 of Windows Vista know four more kinds of button:
 * BS_SPLITBUTTON, BS_DEFSPLITBUTTON (0Ch, 0Dh), BS_COMMANDLINK and
 * BS_DEFCOMMANDLINK (0Eh, 0Fh).  Older systems make a button of such a style
 * and paint nothing: the first page of Python 3.15's set-up had no "Install
 * Now" (seen on NT 3.51).
 *
 * Here such a button becomes a push button for the system, which keeps its
 * keyboard, its mouse and what it tells its window, and is painted by REXSHIM:
 *   command link   an arrow, the text in larger letters, below it the note
 *                  (BCM_SETNOTE); an edge when the pointer is on it
 *   split button   the push button with an arrow behind a line; a click there
 *                  is BCN_DROPDOWN
 * Answered: BCM_SETNOTE, BCM_GETNOTE, BCM_GETNOTELENGTH, BCM_GETIDEALSIZE,
 * BCM_SETDROPDOWNSTATE.  Not done: BCM_SETSHIELD's picture (there is no such
 * consent on these systems), BCM_SETSPLITINFO's pictures.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

typedef LRESULT (CALLBACK *SUB441)(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
BOOL WINAPI rex_SetWindowSubclass(HWND w, SUB441 fn, UINT_PTR id, DWORD_PTR ref);     /* shimapi19.c */
BOOL WINAPI rex_RemoveWindowSubclass(HWND w, SUB441 fn, UINT_PTR id);
LRESULT WINAPI rex_DefSubclassProc(HWND w, UINT m, WPARAM wp, LPARAM lp);
int rexsh_cc6(void);                                             /* shimapi74.c */
typedef struct { int link, hot, drop; WCHAR *note; } VB441;
typedef struct { NMHDR h; RECT r; } DD441;                       /* NMBCDROPDOWN */
#define SPLIT441 16

static int is9x441(void) { return (GetVersion() & 0x80000000UL) != 0; }
static int text441(HWND h, WCHAR *s, int cap)
{
    if (is9x441()) { char a[1024]; int n = GetWindowTextA(h, a, sizeof a); n = MultiByteToWideChar(CP_ACP, 0, a, n, s, cap - 1); s[n] = 0; return n; }
    return GetWindowTextW(h, s, cap);
}
static int draw441(HDC dc, const WCHAR *s, int n, RECT *r, UINT f)
{
    if (is9x441()) { char a[2048]; n = WideCharToMultiByte(CP_ACP, 0, s, n, a, sizeof a, NULL, NULL); return DrawTextA(dc, a, n, r, f); }
    return DrawTextW(dc, s, n, r, f);
}
static void behind441(HWND h, HDC m, const RECT *rc)             /* what the window has there */
{
    HWND p = GetParent(h); HBRUSH b = p ? (HBRUSH)SendMessageA(p, WM_CTLCOLORBTN, (WPARAM)m, (LPARAM)h) : NULL; POINT o; HBRUSH f = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
    FillRect(m, rc, f); DeleteObject(f);
    if (b && b != (HBRUSH)GetStockObject(NULL_BRUSH) && b != (HBRUSH)(ULONG_PTR)(COLOR_BTNFACE + 1)) FillRect(m, rc, b);
    if (p && (!b || b == (HBRUSH)GetStockObject(NULL_BRUSH) || b == (HBRUSH)(ULONG_PTR)(COLOR_BTNFACE + 1) || b == (HBRUSH)(ULONG_PTR)GetClassLongA(h, -10 /* GCL_HBRBACKGROUND; the headers for x64 do not have the name */))) {
        int sv = SaveDC(m); o.x = o.y = 0; MapWindowPoints(h, p, &o, 1); SetWindowOrgEx(m, o.x, o.y, NULL); SendMessageA(p, WM_ERASEBKGND, (WPARAM)m, 0); RestoreDC(m, sv);
    }
}
static void edge441(HDC m, RECT r, int down)
{
    HBRUSH a = CreateSolidBrush(GetSysColor(down ? COLOR_BTNSHADOW : COLOR_BTNHIGHLIGHT)), b = CreateSolidBrush(GetSysColor(down ? COLOR_BTNHIGHLIGHT : COLOR_BTNSHADOW)); RECT q;
    if (GetSysColor(COLOR_BTNHIGHLIGHT) == GetSysColor(COLOR_WINDOW) && !down) { DeleteObject(a); a = CreateSolidBrush(GetSysColor(COLOR_BTNFACE)); }
    SetRect(&q, r.left, r.top, r.right, r.top + 1); FillRect(m, &q, a); SetRect(&q, r.left, r.top, r.left + 1, r.bottom); FillRect(m, &q, a);
    SetRect(&q, r.left, r.bottom - 1, r.right, r.bottom); FillRect(m, &q, b); SetRect(&q, r.right - 1, r.top, r.right, r.bottom); FillRect(m, &q, b);
    DeleteObject(a); DeleteObject(b);
}
/* arrow, text, note; dc NULL: only how high it is */
static int link441(HWND h, VB441 *v, HDC m, RECT rc, int down, int paint, int tight)                /* tight: smaller, where it would not fit */
{
    WCHAR s[1024]; int n = text441(h, s, 1024), dis = !IsWindowEnabled(h), k; HFONT f = (HFONT)SendMessageA(h, WM_GETFONT, 0, 0), big, smal = NULL; LOGFONTA lf; HGDIOBJ of; RECT t = rc; COLORREF c = GetNearestColor(m, v->hot && !dis ? RGB(0, 102, 204) : RGB(0, 51, 153)); TEXTMETRICA tm; int x = 10, w = 18;
    if (!f) f = (HFONT)GetStockObject(SYSTEM_FONT);
    if (GetDeviceCaps(m, BITSPIXEL) * GetDeviceCaps(m, PLANES) < 8) c = v->hot && !dis ? RGB(0, 0, 255) : RGB(0, 0, 128);
    if (dis) c = GetSysColor(COLOR_GRAYTEXT);
    if (GetObjectA(f, sizeof lf, &lf)) { lf.lfHeight = MulDiv(lf.lfHeight ? lf.lfHeight : -13, tight ? 7 : 8, 6); lf.lfWidth = 0; big = CreateFontIndirectA(&lf); if (tight) { lf.lfHeight = MulDiv(lf.lfHeight, 36, 49); smal = CreateFontIndirectA(&lf); } } else big = NULL;
    of = SelectObject(m, big ? big : f); SetBkMode(m, TRANSPARENT); SetTextColor(m, c); GetTextMetricsA(m, &tm);
    t.left += x + w + 8; t.top += tight ? 5 : 9; t.right -= 8; if (down) OffsetRect(&t, 1, 1);
    if (paint) {                                                 /* the arrow, as high as the text's capitals */
        POINT p[7]; int y = t.top + tm.tmHeight / 2, l = rc.left + x + down; HBRUSH g = CreateSolidBrush(dis ? GetSysColor(COLOR_GRAYTEXT) : RGB(0, 128, 0)); HPEN pn = CreatePen(PS_SOLID, 1, dis ? GetSysColor(COLOR_GRAYTEXT) : RGB(0, 128, 0)); HGDIOBJ ob = SelectObject(m, g), op = SelectObject(m, pn);
        p[0].x = l; p[0].y = y - 2; p[1].x = l + 8; p[1].y = y - 2; p[2].x = l + 8; p[2].y = y - 7; p[3].x = l + 15; p[3].y = y; p[4].x = l + 8; p[4].y = y + 7; p[5].x = l + 8; p[5].y = y + 2; p[6].x = l; p[6].y = y + 2;
        Polygon(m, p, 7); SelectObject(m, ob); SelectObject(m, op); DeleteObject(g); DeleteObject(pn);
    }
    k = rc.top;
    { RECT q = t; q.bottom = 32000; draw441(m, s, n, &q, DT_WORDBREAK | DT_CALCRECT); if (paint) { RECT z = t; z.bottom = q.bottom; draw441(m, s, n, &z, DT_WORDBREAK); } k = q.bottom; }
    if (v->note && v->note[0]) {
        RECT q = t; SelectObject(m, smal ? smal : f); q.top = k + 2; q.bottom = 32000; n = lstrlenW(v->note); draw441(m, v->note, n, &q, DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
        if (paint) { RECT z = t; z.top = k + 2; z.bottom = q.bottom < rc.bottom - 3 ? q.bottom : rc.bottom - 3; draw441(m, v->note, n, &z, DT_WORDBREAK | DT_NOPREFIX); }
        k = q.bottom;
    }
    SelectObject(m, of); if (big) DeleteObject(big);
    if (smal) DeleteObject(smal);
    return k + (tight ? 3 : 9) - rc.top;
}
static void paint441(HWND h, VB441 *v, HDC dc)
{
    RECT rc, r; HDC m; HBITMAP b; HGDIOBJ ob; int down = (int)(SendMessageA(h, BM_GETSTATE, 0, 0) & 4) != 0, foc = GetFocus() == h, def = (GetWindowLongA(h, GWL_STYLE) & 0x0F) == BS_DEFPUSHBUTTON;
    GetClientRect(h, &rc); if (rc.right <= 0 || rc.bottom <= 0) return;
    if (v->link) {
        m = CreateCompatibleDC(dc); b = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
        if (m && b) {
            ob = SelectObject(m, b); behind441(h, m, &rc); link441(h, v, m, rc, down, 1, link441(h, v, m, rc, 0, 0, 0) > rc.bottom + 4);
            if (v->hot || down || foc || def) edge441(m, rc, down);
            if (foc) { r = rc; InflateRect(&r, -3, -3); SetTextColor(m, 0); SetBkColor(m, RGB(255, 255, 255)); DrawFocusRect(m, &r); }
            BitBlt(dc, 0, 0, rc.right, rc.bottom, m, 0, 0, SRCCOPY); SelectObject(m, ob);
        }
        if (m) DeleteDC(m);
        if (b) DeleteObject(b);
        return;
    }
    {   /* over the system's push button: a line, a small arrow */
        int x = rc.right - SPLIT441 - 1, y = rc.bottom / 2 - 1, i; HBRUSH s = CreateSolidBrush(GetSysColor(COLOR_BTNSHADOW)), w = CreateSolidBrush(GetSysColor(COLOR_BTNHIGHLIGHT)), k = CreateSolidBrush(GetSysColor(IsWindowEnabled(h) ? COLOR_BTNTEXT : COLOR_GRAYTEXT));
        SetRect(&r, x, 5, x + 1, rc.bottom - 5); FillRect(dc, &r, s); SetRect(&r, x + 1, 5, x + 2, rc.bottom - 5); FillRect(dc, &r, w);
        for (i = 0; i < 4; i++) { SetRect(&r, x + 5 + i + down, y + i + down, x + 12 - i + down, y + i + 1 + down); FillRect(dc, &r, k); }
        DeleteObject(s); DeleteObject(w); DeleteObject(k);
    }
}
/* USER32 of NT 3.x goes up the parents without a look at the end of the chain: for a window that is being destroyed and has
 * lost its parent already it reads through a null pointer (measured on NT 3.51: Python's set-up ended in it when its window
 * was closed - a button told that it loses the focus). */
BOOL WINAPI rex_IsWindowVisible(HWND h)
{
    LONG st; HWND p = h; DWORD v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return IsWindowVisible(h);
    if (!h || !IsWindow(h)) { SetLastError(ERROR_INVALID_WINDOW_HANDLE); return FALSE; }
    for (;;) {
        st = GetWindowLongA(p, GWL_STYLE);
        if (!(st & WS_VISIBLE)) return FALSE;
        if (!(st & WS_CHILD)) return TRUE;
        p = GetParent(p);
        if (!p || !IsWindow(p)) return FALSE;
    }
}
static LRESULT CALLBACK vb441(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref)
{
    VB441 *v = (VB441 *)ref; LRESULT r; HDC dc; RECT rc; PAINTSTRUCT ps; POINT p; int n;
    switch (m) {
    case 0x1609: /* BCM_SETNOTE */
        if (!v->link) return FALSE;
        n = l ? lstrlenW((LPCWSTR)l) : 0; if (v->note) HeapFree(GetProcessHeap(), 0, v->note);
        v->note = (WCHAR *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, ((SIZE_T)n + 1) * sizeof(WCHAR)); if (v->note && n) memcpy(v->note, (LPCWSTR)l, (SIZE_T)n * sizeof(WCHAR));
        InvalidateRect(h, NULL, FALSE);
        return v->note != NULL;
    case 0x160A: /* BCM_GETNOTE */
        if (!v->link) { SetLastError(ERROR_NOT_SUPPORTED); return FALSE; }
        if (!w || !l) return FALSE;
        n = v->note ? lstrlenW(v->note) : 0;
        if (*(DWORD *)w < (DWORD)n + 1) { *(DWORD *)w = (DWORD)n + 1; SetLastError(ERROR_INSUFFICIENT_BUFFER); return FALSE; }
        if (n) memcpy((WCHAR *)l, v->note, (SIZE_T)n * sizeof(WCHAR)); ((WCHAR *)l)[n] = 0; *(DWORD *)w = (DWORD)n;
        return TRUE;
    case 0x160B: return v->link && v->note ? lstrlenW(v->note) : 0; /* BCM_GETNOTELENGTH */
    case 0x1601: /* BCM_GETIDEALSIZE */
        if (!v->link || !l) break;
        SetRect(&rc, 0, 0, ((SIZE *)l)->cx > 0 ? ((SIZE *)l)->cx : 300, 32000); dc = GetDC(h);
        if (!dc) return FALSE;
        ((SIZE *)l)->cx = rc.right; ((SIZE *)l)->cy = link441(h, v, dc, rc, 0, 0, 0); ReleaseDC(h, dc);
        return TRUE;
    case 0x1606: if (v->link) return FALSE; v->drop = w != 0; return TRUE; /* BCM_SETDROPDOWNSTATE */
    case WM_ERASEBKGND: if (v->link) return 1; break;
    case WM_PAINT:
        if (!v->link) break;
        if (w) { paint441(h, v, (HDC)w); return 0; }
        dc = BeginPaint(h, &ps); if (dc) paint441(h, v, dc); EndPaint(h, &ps);
        return 0;
    case WM_TIMER:
        if (w != 441) break;
        GetCursorPos(&p); GetWindowRect(h, &rc);
        if (!PtInRect(&rc, p) || WindowFromPoint(p) != h) { KillTimer(h, 441); v->hot = 0; InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
        GetClientRect(h, &rc);
        if (!v->link && (short)LOWORD(l) >= rc.right - SPLIT441 - 1 && IsWindowEnabled(h)) {
            DD441 d; SetFocus(h); memset(&d, 0, sizeof d); d.h.hwndFrom = h; d.h.idFrom = (ULONG_PTR)GetDlgCtrlID(h); d.h.code = (UINT)-1248 /* BCN_DROPDOWN */; d.r = rc; d.r.left = rc.right - SPLIT441 - 1;
            SendMessageA(GetParent(h), WM_NOTIFY, (WPARAM)d.h.idFrom, (LPARAM)&d);
            return 0;
        }
        break;
    case WM_NCDESTROY:
        rex_RemoveWindowSubclass(h, vb441, id); KillTimer(h, 441); if (v->note) HeapFree(GetProcessHeap(), 0, v->note); HeapFree(GetProcessHeap(), 0, v);
        return rex_DefSubclassProc(h, m, w, l);
    }
    r = rex_DefSubclassProc(h, m, w, l);
    switch (m) {
    case WM_MOUSEMOVE: if (!v->hot && v->link) { v->hot = 1; SetTimer(h, 441, 100, NULL); InvalidateRect(h, NULL, FALSE); } if (GetCapture() != h) break;      /* fall through */
    case WM_PAINT: case BM_SETSTATE: case BM_SETSTYLE: case WM_ENABLE: case WM_SETFOCUS: case WM_KILLFOCUS: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:
    case WM_KEYDOWN: case WM_KEYUP: case WM_SETTEXT: case WM_SETFONT: case WM_CAPTURECHANGED:
        if (!rex_IsWindowVisible(h)) break;
        dc = GetDC(h); if (dc) { paint441(h, v, dc); ReleaseDC(h, dc); }
        break;
    }
    return r;
}
/* one button that was just made */
void rexsh_vbutton(HWND h)
{
    DWORD x = GetVersion(); LONG st; char c[16]; VB441 *v; int t;
    if (LOBYTE(LOWORD(x)) >= 6 || !h || !GetClassNameA(h, c, sizeof c) || lstrcmpiA(c, "Button")) return;
    st = GetWindowLongA(h, GWL_STYLE); t = (int)(st & 0x0F);
    if (t < 0x0C || !rexsh_cc6()) return;
    v = (VB441 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *v); if (!v) return;
    v->link = t >= 0x0E;
    SetWindowLongA(h, GWL_STYLE, (st & ~0x0FL) | (t & 1 ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON));
    if (!rex_SetWindowSubclass(h, vb441, 441, (DWORD_PTR)v)) HeapFree(GetProcessHeap(), 0, v);
    else InvalidateRect(h, NULL, TRUE);
}
static BOOL CALLBACK each441(HWND h, LPARAM l) { (void)l; rexsh_vbutton(h); return TRUE; }
void rexsh_vbuttons(HWND dlg) { if (LOBYTE(LOWORD(GetVersion())) < 6 && rexsh_cc6()) EnumChildWindows(dlg, each441, 0); }
