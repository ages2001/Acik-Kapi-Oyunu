/*
 * shimapi85.c - RetroExtender shim, batch 85: check boxes and radio buttons
 *               with BS_MULTILINE on Windows NT 3.x
 * by ages2001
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
 * Only NT 3.x; other systems draw BS_MULTILINE themselves.
 */
#define REXAPI
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define RX_BS_MULTILINE 0x2000L
#define RX_BS_PUSHLIKE  0x1000L

static const char g_old85[] = "RexMlProc";
#ifdef _WIN64
#define SETPROC85(h, p) SetWindowLongPtrA((h), GWLP_WNDPROC, (LONG_PTR)(p))
#define GETPROC85(h) GetWindowLongPtrA((h), GWLP_WNDPROC)
#else
#define SETPROC85(h, p) SetWindowLongA((h), GWL_WNDPROC, (LONG)(p))
#define GETPROC85(h) (LONG_PTR)GetWindowLongA((h), GWL_WNDPROC)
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

static void text85(HWND h)
{
    RECT rc, tr, cr; HDC dc; HFONT f, of = NULL; HBRUSH br; HWND par = GetParent(h);
    DWORD st = (DWORD)GetWindowLongA(h, GWL_STYLE); UINT fmt = DT_WORDBREAK;
    char buf[1024]; int n, tall, x;
    n = GetWindowTextA(h, buf, sizeof buf);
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
    SetBkMode(dc, TRANSPARENT);
    if (!IsWindowEnabled(h)) SetTextColor(dc, GetSysColor(COLOR_GRAYTEXT));
    if ((st & 0x300) == 0x300) fmt |= DT_CENTER;
    else if (st & 0x200) fmt |= DT_RIGHT;
    cr = tr; cr.right -= 1;
    if (n > 0) {
        DrawTextA(dc, buf, n, &cr, fmt | DT_CALCRECT);
        tall = cr.bottom - cr.top;
        if ((st & 0xC00) == 0x400) tr.top = 0;                                   /* BS_TOP */
        else if ((st & 0xC00) == 0x800) tr.top = rc.bottom - tall;               /* BS_BOTTOM */
        else tr.top = (rc.bottom - tall) / 2;                                    /* centred, as the system does */
        if (tr.top < 0) tr.top = 0;
        tr.bottom = tr.top + tall;
        tr.right -= 1;
        DrawTextA(dc, buf, n, &tr, fmt);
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

static LRESULT CALLBACK ml85(HWND h, UINT m, WPARAM w, LPARAM l)
{
    WNDPROC old = (WNDPROC)GetPropA(h, g_old85);
    LRESULT r;
    if (!old) return DefWindowProcA(h, m, w, l);
    if (m == WM_NCDESTROY) {
        RemovePropA(h, g_old85);
        SETPROC85(h, old);
        return CallWindowProcA(old, h, m, w, l);
    }
    r = CallWindowProcA(old, h, m, w, l);
    switch (m) {
    case WM_PAINT:
        text85(h);
        break;
    case BM_SETCHECK: case BM_SETSTATE: case WM_ENABLE: case WM_SETFOCUS: case WM_KILLFOCUS:
    case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK: case WM_MOUSEMOVE:
    case WM_KEYDOWN: case WM_KEYUP: case WM_SETTEXT: case WM_SETFONT: case WM_CAPTURECHANGED:
        if (IsWindowVisible(h)) text85(h);
        break;
    }
    return r;
}

/* subclass one button when it needs it; 1 when it was */
REXAPI BOOL WINAPI rex_RexMultiLineButton(HWND h)
{
    char cls[16]; DWORD st, t; LONG_PTR old;
    if (!h || !nt3x85() || GetPropA(h, g_old85)) return FALSE;
    if (!GetClassNameA(h, cls, sizeof cls) || lstrcmpiA(cls, "Button")) return FALSE;
    st = (DWORD)GetWindowLongA(h, GWL_STYLE);
    if (!(st & RX_BS_MULTILINE) || (st & (RX_BS_PUSHLIKE | BS_LEFTTEXT))) return FALSE;
    t = st & 0x0F;
    if (t != BS_CHECKBOX && t != BS_AUTOCHECKBOX && t != BS_RADIOBUTTON && t != BS_3STATE && t != BS_AUTO3STATE && t != BS_AUTORADIOBUTTON) return FALSE;
    old = GETPROC85(h);
    if (!old || !SetPropA(h, g_old85, (HANDLE)old)) return FALSE;
    SETPROC85(h, ml85);
    if (IsWindowVisible(h)) InvalidateRect(h, NULL, TRUE);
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
