/*
 * shimapi85.c - RetroExtender shim, batch 85: what Windows 95's buttons can
 *               and those of Windows NT 3.x cannot: BS_MULTILINE, pictures
 *               (BS_BITMAP, BS_ICON, BM_SETIMAGE), BS_PUSHLIKE
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * BS_MULTILINE (0x2000) is a Windows 95 / NT 4.0 button style.  The buttons
 * of Windows NT 3.x draw their text on one line whatever the style: a long
 * check box text runs out of the control, and a line break shows as a block
 * (measured: Notepad++ 8.9's NSIS installer, "Don't use %APPDATA%" option,
 * on NT 3.51).
 *
 * REXSHIM subclasses such a check box or radio button (RexMultiLineButton,
 * called for the controls of dialogs by shimapi25.c and for CreateWindowEx
 * by REXCORE).  The system still paints the button - its box, its state,
 * its colours (WM_CTLCOLORBTN to the parent) - and REXSHIM then paints the
 * text part again: the background, the text broken into lines (DrawText
 * with DT_WORDBREAK), grey when the button is disabled, and the focus
 * rectangle around it.  The system also paints outside WM_PAINT (a click,
 * BM_SETCHECK, the focus); after those messages the button is painted again.
 *
 * Pictures: the two style bits belong to the button's type on NT 3.x, and a
 * button with one of them draws nothing at all (measured on NT 3.1: the flags
 * in the GTA 2 demo's manager, BS_BITMAP | BS_AUTORADIOBUTTON).  They are
 * taken out of the window's style and kept here; the system paints the button
 * and REXSHIM puts the picture where the text was.  BM_SETIMAGE and
 * BM_GETIMAGE are answered here; SendMessage (shimapi22.c) brings buttons in
 * that get a picture before or without the style.
 *
 * BS_TOP and BS_BOTTOM put the box beside the text; NT 3.x knows its middle
 * only, so there the box is painted here, too (the terms page of the .NET
 * Framework 4 set-up: boxes half a line below their texts).
 *
 * BS_PUSHLIKE: a check box or radio button that looks like a push button and
 * stays down while it is checked is drawn here whole, in NT 3.x's own look.
 *
 * Only NT 3.x; other systems draw BS_MULTILINE themselves.
 */
#define REXAPI
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
LRESULT WINAPI rex_CallWindowProcA(WNDPROC, HWND, UINT, WPARAM, LPARAM); LRESULT WINAPI rex_CallWindowProcW(WNDPROC, HWND, UINT, WPARAM, LPARAM);      /* shimapi80.c: a DC goes with the message on NT 3.x */

#define RX_BS_MULTILINE 0x2000L
#define RX_BS_PUSHLIKE  0x1000L

#define RX_BS_PIC       0x00C0L           /* BS_ICON | BS_BITMAP */
#define RX_BM_GETIMAGE  0x00F6
#define RX_BM_SETIMAGE  0x00F7

static const char g_old85[] = "RexMlProc", g_x85[] = "RexBtnX";
typedef struct { HANDLE pic; int icon, on, like; } BX85;     /* the picture, what it is, the style asks for it; BS_PUSHLIKE */
BOOL WINAPI rex_DrawStateA(HDC, HBRUSH, FARPROC, LPARAM, WPARAM, int, int, int, int, UINT);
#ifdef _WIN64
/* (a window stays what it is: taken over with the A form a Unicode button gives its text through the code page, Russian became "?????") */
#define SETPROC85(h, p) (IsWindowUnicode(h) ? SetWindowLongPtrW((h), GWLP_WNDPROC, (LONG_PTR)(p)) : SetWindowLongPtrA((h), GWLP_WNDPROC, (LONG_PTR)(p)))
#define GETPROC85(h) (IsWindowUnicode(h) ? GetWindowLongPtrW((h), GWLP_WNDPROC) : GetWindowLongPtrA((h), GWLP_WNDPROC))      /* (the A form names the ANSI one of the system's two button procedures) */
#else
#define SETPROC85(h, p) (IsWindowUnicode(h) ? SetWindowLongW((h), GWL_WNDPROC, (LONG)(p)) : SetWindowLongA((h), GWL_WNDPROC, (LONG)(p)))
#define GETPROC85(h) (LONG_PTR)(IsWindowUnicode(h) ? GetWindowLongW((h), GWL_WNDPROC) : GetWindowLongA((h), GWL_WNDPROC))
#endif

static int nt3x85(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4;
}

/* the width of the system's check box picture: a quarter of OBM_CHECKBOXES */
static int box85(void)
{
    static int w;
    if (!w) {
        HBITMAP b = LoadBitmapA(NULL, MAKEINTRESOURCEA(32759));   /* OBM_CHECKBOXES */
        BITMAP bm;
        if (b && GetObjectA(b, sizeof bm, &bm)) w = bm.bmWidth / 4;
        if (b) DeleteObject(b);
        if (w <= 0) w = 13;
    }
    return w;
}

/* the box or circle itself, at y, in NT 3.x's own look: OBM_CHECKBOXES has
 * boxes, circles and third states in its rows, and in its columns not
 * checked, checked, and both while the button is held down */
static void mark85(HWND h, HDC dc, HBRUSH br, int y, int height)
{
    HBITMAP b = LoadBitmapA(NULL, MAKEINTRESOURCEA(32759)); BITMAP bm; HDC m; HGDIOBJ o; RECT r; int w, k, row, col; COLORREF tc;
    if (!b) return;
    if (GetObjectA(b, sizeof bm, &bm) && (m = CreateCompatibleDC(dc)) != NULL) {
        w = bm.bmWidth / 4; k = bm.bmHeight / 3;
        col = (int)SendMessageA(h, BM_GETCHECK, 0, 0); row = (GetWindowLongA(h, GWL_STYLE) & 0x0F) == BS_RADIOBUTTON || (GetWindowLongA(h, GWL_STYLE) & 0x0F) == BS_AUTORADIOBUTTON;
        if (col == 2) { row = 2; col = 1; }
        if (SendMessageA(h, BM_GETSTATE, 0, 0) & 4) col += 2;
        if (y == -1) y = height - k;                     /* (BS_BOTTOM) */
        else if (y < 0) y = (height - k) / 2;            /* (the middle) */
        SetRect(&r, 0, 0, box85() + 4, height);
        if (br) FillRect(dc, &r, br); else { HBRUSH f = CreateSolidBrush(GetSysColor(COLOR_WINDOW)); FillRect(dc, &r, f); DeleteObject(f); }
        o = SelectObject(m, b); tc = SetTextColor(dc, RGB(0, 0, 0));
        BitBlt(dc, 0, y, w, k, m, col * w, row * k, SRCCOPY);
        SetTextColor(dc, tc); SelectObject(m, o); DeleteDC(m);
    }
    DeleteObject(b);
}

/* The caption in its own letters: through the system's code page Russian became "?????" on an English Windows NT, while the push buttons beside it,
 * which the system draws, were right (the set-up of Firefox 10, Russian).  Windows 9x keeps no others than its code page's. */
static int capt85(HWND h, WCHAR *w, int cap)
{
    char a[1024]; int n; if (!(GetVersion() & 0x80000000UL)) return GetWindowTextW(h, w, cap);
    n = GetWindowTextA(h, a, sizeof a); w[0] = 0; n = n ? MultiByteToWideChar(CP_ACP, 0, a, n, w, cap - 1) : 0; w[n] = 0; return n;
}
static int line85(HDC dc, const WCHAR *w, int n, RECT *r, UINT f)
{
    char a[2048]; if (!(GetVersion() & 0x80000000UL)) return DrawTextW(dc, w, n, r, f);
    n = n ? WideCharToMultiByte(CP_ACP, 0, w, n, a, sizeof a, NULL, NULL) : 0; return DrawTextA(dc, a, n, r, f);
}
static void text85(HWND h)
{
    RECT rc, tr, cr; HDC dc; HFONT f, of = NULL; HBRUSH br; HWND par = GetParent(h);
    DWORD st = (DWORD)GetWindowLongA(h, GWL_STYLE); UINT fmt = st & RX_BS_MULTILINE ? DT_WORDBREAK : DT_SINGLELINE;
    WCHAR buf[1024]; int n, tall, x;
    n = capt85(h, buf, 1024);
    GetClientRect(h, &rc);
    x = box85() + 4;
    if (x >= rc.right) return;
    dc = GetDC(h);
    if (!dc) return;
    f = (HFONT)SendMessageA(h, WM_GETFONT, 0, 0);
    if (f) of = (HFONT)SelectObject(dc, f);
    br = par ? (HBRUSH)SendMessageA(par, WM_CTLCOLORBTN, (WPARAM)dc, (LPARAM)h) : NULL;      /* (becomes WM_CTLCOLORSTATIC on its way, shimapi80.c) */
    SetRect(&tr, x, 0, rc.right, rc.bottom);
    if (br) FillRect(dc, &tr, br);
    else { HBRUSH b = CreateSolidBrush(GetSysColor(COLOR_WINDOW)); FillRect(dc, &tr, b); DeleteObject(b); SetBkColor(dc, GetSysColor(COLOR_WINDOW)); SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT)); }
    if ((st & 0xC00) == 0x400 || (st & 0xC00) == 0x800) mark85(h, dc, br, (st & 0xC00) == 0x400 ? 0 : -1, rc.bottom);
    else if (br && (HGDIOBJ)br == GetStockObject(NULL_BRUSH)) mark85(h, dc, br, -2, rc.bottom);      /* the parent has painted its background over the box, too (Visual C# 2008's set-up) */
    SetBkMode(dc, TRANSPARENT);
    if (!IsWindowEnabled(h)) SetTextColor(dc, GetSysColor(COLOR_GRAYTEXT));
    if ((st & 0x300) == 0x300) fmt |= DT_CENTER;
    else if (st & 0x200) fmt |= DT_RIGHT;
    cr = tr; cr.right -= 1;
    if (n > 0) {
        line85(dc, buf, n, &cr, fmt | DT_CALCRECT);
        tall = cr.bottom - cr.top;
        if ((st & 0xC00) == 0x400) tr.top = 0;                                   /* BS_TOP */
        else if ((st & 0xC00) == 0x800) tr.top = rc.bottom - tall;               /* BS_BOTTOM */
        else tr.top = (rc.bottom - tall) / 2;                                    /* centred, as the system does */
        if (tr.top < 0) tr.top = 0;
        tr.bottom = tr.top + tall;
        tr.right -= 1;
        line85(dc, buf, n, &tr, fmt);
        if (GetFocus() == h) {
            RECT fr = tr;
            fr.right = fr.left + (cr.right - cr.left);
            if (fmt & DT_CENTER) OffsetRect(&fr, ((tr.right - tr.left) - (cr.right - cr.left)) / 2, 0);
            else if (fmt & DT_RIGHT) OffsetRect(&fr, (tr.right - tr.left) - (cr.right - cr.left), 0);
            InflateRect(&fr, 1, 1);
            IntersectRect(&fr, &fr, &rc);
            DrawFocusRect(dc, &fr);
        }
    }
    if (of) SelectObject(dc, of);
    ReleaseDC(h, dc);
}

/* the picture of a button into rc; x < 0: in the middle */
static void draw85(HDC dc, const BX85 *b, const RECT *rc, int x, int dis, RECT *at)
{
    int w = 32, h = 32, y, sv;
    if (b->icon) { ICONINFO ii; BITMAP bm; if (GetIconInfo((HICON)b->pic, &ii)) { HBITMAP hb = ii.hbmColor ? ii.hbmColor : ii.hbmMask; if (GetObjectA(hb, sizeof bm, &bm)) { w = bm.bmWidth; h = ii.hbmColor ? bm.bmHeight : bm.bmHeight / 2; } if (ii.hbmColor) DeleteObject(ii.hbmColor); if (ii.hbmMask) DeleteObject(ii.hbmMask); } }
    else { BITMAP bm; if (GetObjectA(b->pic, sizeof bm, &bm)) { w = bm.bmWidth; h = bm.bmHeight; } }
    if (x < 0) x = (rc->left + rc->right - w) / 2;
    y = (rc->top + rc->bottom - h) / 2;
    sv = SaveDC(dc); IntersectClipRect(dc, rc->left, rc->top, rc->right, rc->bottom);
    rex_DrawStateA(dc, NULL, NULL, (LPARAM)b->pic, 0, x, y, w, h, (b->icon ? 3 : 4) | (dis ? 0x20 : 0));      /* DST_ICON, DST_BITMAP; DSS_DISABLED */
    RestoreDC(dc, sv);
    SetRect(at, x, y, x + w, y + h);
}
static HBRUSH back85(HWND h, HDC dc, int *mine)                 /* what lies behind a check box */
{
    HWND par = GetParent(h); HBRUSH br = par ? (HBRUSH)SendMessageA(par, WM_CTLCOLORBTN, (WPARAM)dc, (LPARAM)h) : NULL;
    *mine = !br; return br ? br : CreateSolidBrush(GetSysColor(COLOR_WINDOW));
}
static void edge85(HDC dc, RECT r, int def, int down)           /* a push button's frame and edges, as NT 3.x paints them */
{
    HBRUSH bb = (HBRUSH)GetStockObject(BLACK_BRUSH), w = (HBRUSH)GetStockObject(WHITE_BRUSH), lo = CreateSolidBrush(GetSysColor(COLOR_BTNSHADOW)); RECT q; int k;
    for (k = 0; k <= def; k++) {
        SetRect(&q, r.left + !k, r.top, r.right - !k, r.top + 1); FillRect(dc, &q, bb); SetRect(&q, r.left + !k, r.bottom - 1, r.right - !k, r.bottom); FillRect(dc, &q, bb);
        SetRect(&q, r.left, r.top + !k, r.left + 1, r.bottom - !k); FillRect(dc, &q, bb); SetRect(&q, r.right - 1, r.top + !k, r.right, r.bottom - !k); FillRect(dc, &q, bb);
        InflateRect(&r, -1, -1);
    }
    if (down) { SetRect(&q, r.left, r.top, r.right, r.top + 1); FillRect(dc, &q, lo); SetRect(&q, r.left, r.top, r.left + 1, r.bottom); FillRect(dc, &q, lo); }
    else for (k = 0; k < 2; k++) {
        SetRect(&q, r.left, r.top, r.right, r.top + 1); FillRect(dc, &q, w); SetRect(&q, r.left, r.top, r.left + 1, r.bottom); FillRect(dc, &q, w);
        SetRect(&q, r.left, r.bottom - 1, r.right, r.bottom); FillRect(dc, &q, lo); SetRect(&q, r.right - 1, r.top, r.right, r.bottom); FillRect(dc, &q, lo);
        InflateRect(&r, -1, -1);
    }
    DeleteObject(lo);
}
void rexsh_btnedge(HDC dc, RECT r, int def, int down) { edge85(dc, r, def, down); }      /* (shimapi337.c) */
static void pic85(HWND h, BX85 *b)                              /* over the text the system has just painted */
{
    RECT rc, at; HDC dc = GetDC(h); int t = (int)(GetWindowLongA(h, GWL_STYLE) & 0x0F), dis = !IsWindowEnabled(h), mine = 0;
    if (!dc) return;
    GetClientRect(h, &rc);
    if (t <= 1) {
        int d = 3 + t, down = (int)(SendMessageA(h, BM_GETSTATE, 0, 0) & 4) != 0;
        HBRUSH br = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
        /* (the edges as well: a text wider than the button - "Save" on a small button with a diskette - left its first points on them) */
        if (down) { RECT f = rc; InflateRect(&f, -1 - t, -1 - t); FillRect(dc, &f, br); }
        edge85(dc, rc, t, down);
        InflateRect(&rc, -d, -d); FillRect(dc, &rc, br); DeleteObject(br);
        if (down) OffsetRect(&rc, 1, 1);
        draw85(dc, b, &rc, -1, dis, &at);
        if (GetFocus() == h) { InflateRect(&rc, -1, -1); SetBkColor(dc, GetSysColor(COLOR_BTNFACE)); SetTextColor(dc, 0); DrawFocusRect(dc, &rc); }
    } else {
        HBRUSH br = back85(h, dc, &mine);
        rc.left = box85() + 4;
        if (rc.left < rc.right) {
            FillRect(dc, &rc, br); draw85(dc, b, &rc, rc.left, dis, &at);
            if (GetFocus() == h) { InflateRect(&at, 1, 1); IntersectRect(&at, &at, &rc); DrawFocusRect(dc, &at); }
        }
        if (mine) DeleteObject(br);
    }
    ReleaseDC(h, dc);
}
/* a push button with BS_MULTILINE whose text has more lines than one, or is wider than the button (FurMark's "Preset:2160 (4K/UHD)") */
static void push85(HWND h)
{
    RECT rc, at, r; HDC dc; HFONT f, of = NULL; HBRUSH br; WCHAR buf[1024]; DWORD st = (DWORD)GetWindowLongA(h, GWL_STYLE); UINT fmt = DT_WORDBREAK; int t = (int)(st & 0x0F), n = capt85(h, buf, 1024), i, d = 3 + t, down, tall;
    if (n <= 0 || (dc = GetDC(h)) == NULL) return;
    GetClientRect(h, &rc); f = (HFONT)SendMessageA(h, WM_GETFONT, 0, 0); if (f) of = (HFONT)SelectObject(dc, f);
    for (i = 0; i < n && buf[i] != '\n'; i++) ;
    SetRect(&at, 0, 0, 0, 0); line85(dc, buf, n, &at, DT_SINGLELINE | DT_CALCRECT);
    if (i < n || at.right > rc.right - 2 * d) {
        down = (int)(SendMessageA(h, BM_GETSTATE, 0, 0) & 4) != 0; br = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
        r = rc; InflateRect(&r, -1 - t, -1 - t); FillRect(dc, &r, br); DeleteObject(br); edge85(dc, rc, t, down);
        InflateRect(&rc, -d, -d); if (down) OffsetRect(&rc, 1, 1);
        IntersectClipRect(dc, rc.left, rc.top, rc.right, rc.bottom);
        if ((st & 0x300) == 0 || (st & 0x300) == 0x300) fmt |= DT_CENTER; else if (st & 0x200) fmt |= DT_RIGHT;
        at = rc; line85(dc, buf, n, &at, fmt | DT_CALCRECT); tall = at.bottom - at.top; r = rc;
        if ((st & 0xC00) == 0x800) r.top = rc.bottom - tall; else if ((st & 0xC00) != 0x400 && tall < rc.bottom - rc.top) r.top += (rc.bottom - rc.top - tall) / 2;
        SetBkMode(dc, TRANSPARENT); SetTextColor(dc, GetSysColor(IsWindowEnabled(h) ? COLOR_BTNTEXT : COLOR_GRAYTEXT)); line85(dc, buf, n, &r, fmt);
        if (GetFocus() == h) { SetBkMode(dc, OPAQUE); SetBkColor(dc, GetSysColor(COLOR_BTNFACE)); SetTextColor(dc, 0); InflateRect(&rc, -1, -1); DrawFocusRect(dc, &rc); }
    }
    if (of) SelectObject(dc, of);
    ReleaseDC(h, dc);
}
static void like85(HWND h, BX85 *b, HDC dc)                     /* BS_PUSHLIKE */
{
    RECT rc, r, at; int st = (int)SendMessageA(h, BM_GETSTATE, 0, 0), on = (st & 3) != 0, down = (st & 4) != 0, dis = !IsWindowEnabled(h), n, k; WCHAR buf[1024];
    COLORREF face = GetSysColor(COLOR_BTNFACE), lo = GetSysColor(COLOR_BTNSHADOW), hi = RGB(255, 255, 255); HBRUSH br, bb = (HBRUSH)GetStockObject(BLACK_BRUSH); HFONT f, of = NULL;
    GetClientRect(h, &rc); r = rc;
    SetRect(&at, 1, 0, rc.right - 1, 1); FillRect(dc, &at, bb); SetRect(&at, 1, rc.bottom - 1, rc.right - 1, rc.bottom); FillRect(dc, &at, bb);      /* a frame without its corners */
    SetRect(&at, 0, 1, 1, rc.bottom - 1); FillRect(dc, &at, bb); SetRect(&at, rc.right - 1, 1, rc.right, rc.bottom - 1); FillRect(dc, &at, bb);
    InflateRect(&r, -1, -1);
    if (on && !down) {                                           /* checked: every other point white */
        static const WORD g[8] = { 0x5555, 0xAAAA, 0x5555, 0xAAAA, 0x5555, 0xAAAA, 0x5555, 0xAAAA }; HBITMAP bm = CreateBitmap(8, 8, 1, 1, g);
        br = CreatePatternBrush(bm); DeleteObject(bm); SetTextColor(dc, face); SetBkColor(dc, hi);
    } else br = CreateSolidBrush(face);
    FillRect(dc, &r, br); DeleteObject(br);
    br = CreateSolidBrush(lo);
    if (on || down) { SetRect(&at, r.left, r.top, r.right, r.top + 1); FillRect(dc, &at, br); SetRect(&at, r.left, r.top, r.left + 1, r.bottom); FillRect(dc, &at, br); }
    else for (k = 0; k < 2; k++) {
        HBRUSH w = (HBRUSH)GetStockObject(WHITE_BRUSH);
        SetRect(&at, r.left + k, r.top + k, r.right - k, r.top + k + 1); FillRect(dc, &at, w); SetRect(&at, r.left + k, r.top + k, r.left + k + 1, r.bottom - k); FillRect(dc, &at, w);
        SetRect(&at, r.left + k, r.bottom - k - 1, r.right - k, r.bottom - k); FillRect(dc, &at, br); SetRect(&at, r.right - k - 1, r.top + k, r.right - k, r.bottom - k); FillRect(dc, &at, br);
    }
    DeleteObject(br);
    InflateRect(&r, -2, -2); if (on || down) OffsetRect(&r, 1, 1);
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, GetSysColor(dis ? COLOR_GRAYTEXT : COLOR_BTNTEXT));
    if (b->on && b->pic) draw85(dc, b, &r, -1, dis, &at);
    else {
        n = capt85(h, buf, 1024); f = (HFONT)SendMessageA(h, WM_GETFONT, 0, 0); if (f) of = (HFONT)SelectObject(dc, f);
        at = r;
        if (GetWindowLongA(h, GWL_STYLE) & RX_BS_MULTILINE) { line85(dc, buf, n, &at, DT_WORDBREAK | DT_CENTER | DT_CALCRECT); k = (r.bottom - r.top - (at.bottom - at.top)) / 2; at = r; if (k > 0) at.top += k; line85(dc, buf, n, &at, DT_WORDBREAK | DT_CENTER); }
        else line85(dc, buf, n, &at, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
        if (of) SelectObject(dc, of);
    }
    if (GetFocus() == h) { InflateRect(&r, -1, -1); SetBkColor(dc, face); SetTextColor(dc, 0); DrawFocusRect(dc, &r); }
}
/* the picture bits out of the window's style, where the system would take them for a type it does not know */
static void take85(HWND h, BX85 *b)
{
    DWORD st = (DWORD)GetWindowLongA(h, GWL_STYLE);
    if (st & RX_BS_PIC) { b->on = 1; SetWindowLongA(h, GWL_STYLE, (LONG)(st & ~(DWORD)RX_BS_PIC)); }
}
static void again85(HWND h, BX85 *b)
{
    if ((GetWindowLongA(h, GWL_STYLE) & 0x0F) == BS_OWNERDRAW) return;     /* its owner has painted it (CrystalDiskMark makes its buttons such after the dialog is there) */
    if (!b) { if ((GetWindowLongA(h, GWL_STYLE) & 0x0F) <= 1) push85(h); else text85(h); }
    else if (b->like) { HDC dc = GetDC(h); if (dc) { like85(h, b, dc); ReleaseDC(h, dc); } }
    else if (b->on && b->pic) pic85(h, b);
    else if (GetWindowLongA(h, GWL_STYLE) & (RX_BS_MULTILINE | 0xC00) && (GetWindowLongA(h, GWL_STYLE) & 0x0F) > 1) text85(h);
}

BOOL WINAPI rex_IsWindowVisible(HWND h);                         /* shimapi441.c: also while the window is being destroyed */
static LRESULT CALLBACK ml85(HWND h, UINT m, WPARAM w, LPARAM l)
{
    WNDPROC old = (WNDPROC)GetPropA(h, g_old85); BX85 *b = (BX85 *)GetPropA(h, g_x85);
    LRESULT r;
    int u = IsWindowUnicode(h);
    if (!old) return u ? DefWindowProcW(h, m, w, l) : DefWindowProcA(h, m, w, l);
    if (b) {
        if (m == RX_BM_GETIMAGE) return b->pic && (w == 1) == b->icon ? (LRESULT)b->pic : 0;
        if (m == RX_BM_SETIMAGE) {
            r = (LRESULT)b->pic; b->pic = (HANDLE)l; b->icon = w == 1;
            take85(h, b); InvalidateRect(h, NULL, !b->like && (GetWindowLongA(h, GWL_STYLE) & 0x0F) > 1);
            return r;
        }
        if (m == WM_PAINT) take85(h, b);
        if (b->like && (m == WM_ERASEBKGND || (m == WM_PAINT && !w))) {
            if (m == WM_PAINT) { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); if (dc) like85(h, b, dc); EndPaint(h, &ps); return 0; }
            return 1;
        }
    }
    if (m == WM_NCDESTROY) {
        RemovePropA(h, g_old85);
        if (b) { RemovePropA(h, g_x85); HeapFree(GetProcessHeap(), 0, b); }
        SETPROC85(h, old);
        return u ? rex_CallWindowProcW(old, h, m, w, l) : rex_CallWindowProcA(old, h, m, w, l);
    }
    r = u ? rex_CallWindowProcW(old, h, m, w, l) : rex_CallWindowProcA(old, h, m, w, l);
    switch (m) {
    case WM_PAINT:
        again85(h, b);
        break;
    case BM_SETCHECK: case BM_SETSTATE: case BM_SETSTYLE: case WM_ENABLE: case WM_SETFOCUS: case WM_KILLFOCUS:
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK: case WM_MOUSEMOVE:
    case WM_KEYDOWN: case WM_KEYUP: case WM_SETTEXT: case WM_SETFONT: case WM_CAPTURECHANGED:
        if (rex_IsWindowVisible(h)) again85(h, b);
        break;
    }
    return r;
}

int rexsh_ml85(HWND h) { return GetPropA(h, g_old85) != NULL; }
/* subclass one button when it needs it; 1 when it was */
static BOOL sub85(HWND h, int pic);
REXAPI BOOL WINAPI rex_RexMultiLineButton(HWND h)
{
    return sub85(h, 0);
}
/* BM_SETIMAGE to a button that came without the style (shimapi22.c) */
void rexsh_btnimage(HWND h) { if (h && nt3x85()) sub85(h, 1); }
static BOOL sub85(HWND h, int pic)
{
    char cls[16]; DWORD st, t; LONG_PTR old; int check, like;
    if (!h || !nt3x85() || GetPropA(h, g_old85)) return FALSE;
    if (!GetClassNameA(h, cls, sizeof cls) || lstrcmpiA(cls, "Button")) return FALSE;
    st = (DWORD)GetWindowLongA(h, GWL_STYLE); t = st & 0x0F;
    check = t == BS_CHECKBOX || t == BS_AUTOCHECKBOX || t == BS_RADIOBUTTON || t == BS_3STATE || t == BS_AUTO3STATE || t == BS_AUTORADIOBUTTON;
    if (!check && t > 1) return FALSE;
    if (st & RX_BS_PIC) pic = 1;
    like = check && (st & RX_BS_PUSHLIKE);
    if (!check && (st & RX_BS_MULTILINE)) ;                          /* (a push button) */
    else if (!pic && !like && (!check || !(st & (RX_BS_MULTILINE | 0xC00)) || (st & 0xC00) == 0xC00 && !(st & RX_BS_MULTILINE) || (st & BS_LEFTTEXT))) return FALSE;
    if (pic || like) {
        BX85 *b = (BX85 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *b);
        if (!b) return FALSE;
        b->like = like;
        if (!SetPropA(h, g_x85, (HANDLE)b)) { HeapFree(GetProcessHeap(), 0, b); return FALSE; }
        take85(h, b);
    }
    old = GETPROC85(h);
    if (!old || !SetPropA(h, g_old85, (HANDLE)old)) return FALSE;
    SETPROC85(h, ml85);
    if (rex_IsWindowVisible(h)) InvalidateRect(h, NULL, TRUE);
    return TRUE;
}

static BOOL CALLBACK each85(HWND c, LPARAM l)
{
    (void)l;
    rex_RexMultiLineButton(c);
    return TRUE;
}
/* every such button of a dialog (shimapi25.c, at WM_INITDIALOG) */
void rexsh_mlbuttons(HWND dlg)
{
    if (dlg && nt3x85()) EnumChildWindows(dlg, each85, 0);
}

/* ---- the background of an owner-drawn button ----
 * Since Windows 95 / NT 4.0 the button clears it with the brush its parent
 * answers to WM_CTLCOLORBTN.  NT 3.1's button does not ask: it takes the
 * brush that the last button painted on the whole desktop got (measured: a
 * probe and WINSRV.DLL, which keeps that brush in one variable) - the link on
 * the last page of NSIS's wizards, an owner-drawn button on a white page,
 * stood on a grey strip because "Finish" had been painted before it. */
typedef LRESULT (CALLBACK *RX85_SUB)(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
BOOL WINAPI rex_SetWindowSubclass(HWND w, RX85_SUB fn, UINT_PTR id, DWORD_PTR ref);       /* shimapi19.c */
BOOL WINAPI rex_RemoveWindowSubclass(HWND w, RX85_SUB fn, UINT_PTR id);
LRESULT WINAPI rex_DefSubclassProc(HWND w, UINT m, WPARAM wp, LPARAM lp);
static LRESULT CALLBACK own85(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref)
{
    (void)id; (void)ref;
    if (m == WM_ERASEBKGND && w && (GetWindowLongA(h, GWL_STYLE) & 0x0F) == BS_OWNERDRAW) {
        HWND p = GetParent(h); RECT r; HBRUSH b = p ? (HBRUSH)SendMessageA(p, WM_CTLCOLORBTN, w, (LPARAM)h) : NULL;
        if (b) { GetClientRect(h, &r); FillRect((HDC)w, &r, b); return 1; }
    }
    if (m == WM_NCDESTROY) rex_RemoveWindowSubclass(h, own85, 85);
    return rex_DefSubclassProc(h, m, w, l);
}
/* called for each button of a dialog, each one a program creates, and when a style is changed to BS_OWNERDRAW */
void rexsh_ownbutton(HWND h)
{
    char c[16];
    if (nt3x85() && (GetWindowLongA(h, GWL_STYLE) & (WS_CHILD | 0x0F)) == (WS_CHILD | BS_OWNERDRAW) && GetClassNameA(h, c, sizeof c) && !lstrcmpiA(c, "Button"))
        rex_SetWindowSubclass(h, own85, 85, 0);
}
static BOOL CALLBACK ownenum85(HWND h, LPARAM l) { (void)l; rexsh_ownbutton(h); return TRUE; }
void rexsh_ownbuttons(HWND dlg) { EnumChildWindows(dlg, ownenum85, 0); }
