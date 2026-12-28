/*
 * shimapi337.c - RetroExtender shim, batch 337: the buttons of common controls
 *                6 ask their window how to paint them (NM_CUSTOMDRAW)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * With a manifest for common controls 6 a push button tells its parent before
 * its ground and before its text is painted (WM_NOTIFY, NM_CUSTOMDRAW), and
 * the parent may write the text itself.  Windows XP's Calculator does so: its
 * digits are blue and its functions red, and the text of a key comes from a
 * table - the dialog template has "sqt" where the key reads "sqrt".  The
 * buttons of the systems before XP send nothing; there every key was black.
 *
 * REXSHIM stands behind the button's procedure in such a program.  The system
 * paints the button; then the button is painted once more into a bitmap, its
 * ground, its frame as this system draws it, and the parent is asked.  What it
 * painted, or the text in the colour or font it set, goes to the screen.  A
 * parent that wants nothing leaves the system's own button as it is.
 *
 *   rexsh_cdbutton    one button; from shimapi143.c for the ones a program
 *                     creates, from shimapi25.c for those of a dialog
 *   rexsh_cdwant      does this program have such buttons here?
 *
 * Push buttons only.  Check boxes, group boxes: not yet.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

typedef LRESULT (CALLBACK *SUB337)(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
BOOL WINAPI rex_SetWindowSubclass(HWND w, SUB337 fn, UINT_PTR id, DWORD_PTR ref);     /* shimapi19.c */
BOOL WINAPI rex_RemoveWindowSubclass(HWND w, SUB337 fn, UINT_PTR id);
LRESULT WINAPI rex_DefSubclassProc(HWND w, UINT m, WPARAM wp, LPARAM lp);
int rexsh_cc6(void);                                             /* shimapi74.c */
void rexsh_btnedge(HDC dc, RECT r, int def, int down);          /* shimapi85.c: NT 3.x's frame */

typedef struct { HWND from; ULONG_PTR id; UINT code; DWORD stage; HDC dc; RECT rc; ULONG_PTR item; UINT state; LPARAM lp; } CD337;      /* NMCUSTOMDRAW */

static int nt3_337(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4; }
int rexsh_cdwant(void)
{
    static int r = -1; DWORD v = GetVersion();
    if (r < 0) r = ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) < 5 || (LOBYTE(LOWORD(v)) == 5 && !HIBYTE(LOWORD(v)))) && rexsh_cc6();
    return r;
}

static void frame337(HWND h, HDC dc, const RECT *rc, int def, int down)
{
    RECT r = *rc; HBRUSH b = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
    FillRect(dc, &r, b); DeleteObject(b);
    if (nt3_337()) { HBRUSH g = (HBRUSH)SendMessageA(GetParent(h), WM_CTLCOLORBTN, (WPARAM)dc, (LPARAM)h); RECT p; int i;      /* the four corners are the dialog's */
        for (i = 0; g && !def && i < 4; i++) { SetRect(&p, i & 1 ? r.right - 1 : 0, i & 2 ? r.bottom - 1 : 0, i & 1 ? r.right : 1, i & 2 ? r.bottom : 1); FillRect(dc, &p, g); }
        rexsh_btnedge(dc, r, def, down); return; }
    if (def) { FrameRect(dc, &r, (HBRUSH)GetStockObject(BLACK_BRUSH)); InflateRect(&r, -1, -1); }
    if (def && down) { b = CreateSolidBrush(GetSysColor(COLOR_BTNSHADOW)); FrameRect(dc, &r, b); DeleteObject(b); }
    else {
        typedef BOOL (WINAPI *P)(HDC, LPRECT, UINT, UINT); static P f;
        if (!f) f = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "DrawFrameControl");
        if (f) f(dc, &r, 4 /* DFC_BUTTON */, 0x0010 /* DFCS_BUTTONPUSH */ | (down ? 0x0200 : 0));
    }
}
/* the button again, as its window wants it; dc: its own */
static void paint337(HWND h, HDC dc)
{
    HWND p = GetParent(h); RECT rc, t; HDC m; HBITMAP b; HGDIOBJ ob, of, f0; LONG st = GetWindowLongA(h, GWL_STYLE); int push = (int)(SendMessageA(h, BM_GETSTATE, 0, 0) & 4) != 0, def = (st & 0x0F) == BS_DEFPUSHBUTTON;
    CD337 n; LRESULT r; COLORREF tc; HFONT f; int put = 0, dis = !IsWindowEnabled(h);
    if (!p || !GetClientRect(h, &rc) || rc.right <= 0 || rc.bottom <= 0) return;
    m = CreateCompatibleDC(dc); b = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
    if (!m || !b) { if (m) DeleteDC(m); if (b) DeleteObject(b); return; }
    ob = SelectObject(m, b); f = (HFONT)SendMessageA(h, WM_GETFONT, 0, 0); of = SelectObject(m, f ? (HGDIOBJ)f : GetStockObject(SYSTEM_FONT));
    memset(&n, 0, sizeof n);
    n.from = h; n.id = (ULONG_PTR)GetDlgCtrlID(h); n.code = (UINT)-12 /* NM_CUSTOMDRAW */; n.stage = 3 /* CDDS_PREERASE */; n.dc = m; n.rc = rc;
    n.state = (push ? 1 : 0) | (dis ? 4 : 0) | (GetFocus() == h ? 0x10 : 0) | (def ? 0x20 : 0);
    {   HBRUSH g = CreateSolidBrush(GetSysColor(COLOR_BTNFACE)); FillRect(m, &rc, g); DeleteObject(g); }
    SetBkColor(m, GetSysColor(COLOR_BTNFACE)); tc = GetSysColor(dis ? COLOR_GRAYTEXT : COLOR_BTNTEXT); SetTextColor(m, tc);
    r = SendMessageA(p, WM_NOTIFY, (WPARAM)n.id, (LPARAM)&n);
    if (r & 4 /* CDRF_SKIPDEFAULT */) put = 1;
    else {
        frame337(h, m, &rc, def, push);
        SetBkColor(m, GetSysColor(COLOR_BTNFACE)); SetTextColor(m, tc);
        if (r & 0x40 /* CDRF_NOTIFYPOSTERASE */) { n.stage = 4; SendMessageA(p, WM_NOTIFY, (WPARAM)n.id, (LPARAM)&n); put = 1; }
        n.stage = 1 /* CDDS_PREPAINT */; f0 = GetCurrentObject(m, OBJ_FONT);
        r = SendMessageA(p, WM_NOTIFY, (WPARAM)n.id, (LPARAM)&n);
        if (r & 4) put = 1;
        else if (put || GetTextColor(m) != tc || GetCurrentObject(m, OBJ_FONT) != f0) {                      /* its own colour, its own font: the text here */
            WCHAR s[512]; int k = GetWindowTextW(h, s, 512); UINT fm = DT_CENTER | DT_VCENTER | DT_SINGLELINE;
            put = 1; t = rc; InflateRect(&t, -3 - def, -3 - def); if (push) OffsetRect(&t, 1, 1);
            SetBkMode(m, TRANSPARENT);
            if (k <= 0 && (GetVersion() & 0x80000000UL)) { char a[512]; k = GetWindowTextA(h, a, 512); DrawTextA(m, a, k, &t, fm); }
            else DrawTextW(m, s, k, &t, fm);
        } else if (!put) { BitBlt(m, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY); }                       /* (the system's, for the last question) */
        if (r & 0x10 /* CDRF_NOTIFYPOSTPAINT */) { n.stage = 2; SendMessageA(p, WM_NOTIFY, (WPARAM)n.id, (LPARAM)&n); put = 1; }
        if (put && !(r & 0x100 /* CDRF_SKIPPOSTPAINT */) && GetFocus() == h) { t = rc; InflateRect(&t, -4 - def, -4 - def); if (push && nt3_337()) OffsetRect(&t, 1, 1); SetTextColor(m, 0); SetBkColor(m, GetSysColor(COLOR_BTNFACE)); DrawFocusRect(m, &t); }
    }
    if (put) BitBlt(dc, 0, 0, rc.right, rc.bottom, m, 0, 0, SRCCOPY);
    SelectObject(m, of); SelectObject(m, ob); DeleteDC(m); DeleteObject(b);
}
BOOL WINAPI rex_IsWindowVisible(HWND h);                         /* shimapi441.c: also while the window is being destroyed */
static LRESULT CALLBACK cd337(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref)
{
    LRESULT r; HDC dc;
    (void)id; (void)ref;
    r = rex_DefSubclassProc(h, m, w, l);
    switch (m) {
    case WM_NCDESTROY: rex_RemoveWindowSubclass(h, cd337, 337); break;
    case WM_PAINT: case BM_SETSTATE: case BM_SETSTYLE: case WM_ENABLE: case WM_SETFOCUS: case WM_KILLFOCUS:
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK: case WM_MOUSEMOVE:
    case WM_KEYDOWN: case WM_KEYUP: case WM_SETTEXT: case WM_SETFONT: case WM_CAPTURECHANGED:
        if (m == WM_MOUSEMOVE && GetCapture() != h) break;                   /* (nothing changes) */
        if (!rex_IsWindowVisible(h) || (GetWindowLongA(h, GWL_STYLE) & 0x0F) > BS_DEFPUSHBUTTON) break;
        if (m == WM_PAINT && w) { paint337(h, (HDC)w); break; }
        dc = GetDC(h);
        if (dc) { paint337(h, dc); ReleaseDC(h, dc); }
        break;
    }
    return r;
}
void rexsh_cdbutton(HWND h)
{
    char c[16]; LONG st;
    if (!h || !rexsh_cdwant() || !GetClassNameA(h, c, sizeof c) || lstrcmpiA(c, "Button")) return;
    st = GetWindowLongA(h, GWL_STYLE);
    if ((st & WS_CHILD) && (st & 0x0F) <= BS_DEFPUSHBUTTON) rex_SetWindowSubclass(h, cd337, 337, 0);
}
static BOOL CALLBACK each337(HWND h, LPARAM l) { (void)l; rexsh_cdbutton(h); return TRUE; }
void rexsh_cdbuttons(HWND dlg) { if (rexsh_cdwant()) EnumChildWindows(dlg, each337, 0); }
