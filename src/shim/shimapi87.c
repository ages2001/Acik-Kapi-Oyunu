/*
 * shimapi87.c - RetroExtender shim, batch 87: WM_PRINT on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * WM_PRINT (0x0317) asks a window to draw itself into a given DC - the
 * client area (PRF_CLIENT: WM_PRINTCLIENT), its background (PRF_ERASEBKGND:
 * WM_ERASEBKGND) and its children (PRF_CHILDREN).  DefWindowProc does this
 * since Windows 95 / NT 4.0; on NT 3.x it does nothing.  Programs that draw
 * a control into a memory bitmap and copy that to the screen (double
 * buffering: Notepad++ 8.9's tab bar and status bar, through
 * DefSubclassProc) then showed black bars on NT 3.51.
 *
 * Here DefWindowProc (shimapi80.c's, NT 3.x) and DefSubclassProc (comctl32
 * #413, bound to REXSHIM on NT 3.x) answer WM_PRINT as the later systems
 * do: WM_ERASEBKGND and WM_PRINTCLIENT go down the same chain, the visible
 * children are printed at their place.  PRF_NONCLIENT draws the frame the
 * window has (WS_BORDER, a 3D edge).
 */
#define REXAPI
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define RX_WM_PRINT       0x0317
#define RX_WM_PRINTCLIENT 0x0318
#define RX_PRF_CHECKVISIBLE 0x01
#define RX_PRF_NONCLIENT    0x02
#define RX_PRF_CLIENT       0x04
#define RX_PRF_ERASEBKGND   0x08
LRESULT WINAPI rex_SendMessageA(HWND, UINT, WPARAM, LPARAM); LRESULT WINAPI rex_SendMessageW(HWND, UINT, WPARAM, LPARAM);
#define RX_PRF_CHILDREN     0x10
#define RX_PRF_OWNED        0x20

typedef LRESULT (WINAPI *RX87_SEND)(HWND, UINT, WPARAM, LPARAM);

int rexsh_nt3x87(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4;
}

typedef struct { HWND parent; HDC dc; DWORD fl; } RX87_KIDS;

static void frame87(HWND h, HDC dc, RECT *wr)
{
    DWORD st = (DWORD)GetWindowLongA(h, GWL_STYLE), ex = (DWORD)GetWindowLongA(h, GWL_EXSTYLE);
    RECT r; HPEN dk, lt, old;
    SetRect(&r, 0, 0, wr->right - wr->left, wr->bottom - wr->top);
    if (ex & 0x00000200UL) {                            /* WS_EX_CLIENTEDGE: sunken, two pixels */
        dk = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_BTNSHADOW)); lt = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_BTNHIGHLIGHT));
        old = (HPEN)SelectObject(dc, dk);
        MoveToEx(dc, r.left, r.bottom - 1, NULL); LineTo(dc, r.left, r.top); LineTo(dc, r.right, r.top);
        SelectObject(dc, lt);
        MoveToEx(dc, r.right - 1, r.top, NULL); LineTo(dc, r.right - 1, r.bottom - 1); LineTo(dc, r.left - 1, r.bottom - 1);
        SelectObject(dc, old); DeleteObject(dk); DeleteObject(lt);
    } else if ((st & WS_BORDER) || (ex & 0x00020000UL)) {
        HBRUSH b = CreateSolidBrush(GetSysColor((st & WS_BORDER) ? COLOR_WINDOWFRAME : COLOR_BTNSHADOW));
        FrameRect(dc, &r, b); DeleteObject(b);
    }
}

LRESULT rexsh_print(HWND h, HDC dc, DWORD fl, RX87_SEND send);
static BOOL CALLBACK kid87(HWND c, LPARAM l)
{
    RX87_KIDS *k = (RX87_KIDS *)l; RECT r; POINT o, prev;
    if (GetParent(c) != k->parent || !IsWindowVisible(c)) return TRUE;   /* direct children only */
    GetWindowRect(c, &r);
    o.x = r.left; o.y = r.top;
    ScreenToClient(k->parent, &o);
    {
        int sv = SaveDC(k->dc);
        GetViewportOrgEx(k->dc, &prev);
        SetViewportOrgEx(k->dc, prev.x + o.x, prev.y + o.y, NULL);
        IntersectClipRect(k->dc, 0, 0, r.right - r.left, r.bottom - r.top);
        rexsh_print(c, k->dc, k->fl | RX_PRF_NONCLIENT | RX_PRF_CLIENT | RX_PRF_ERASEBKGND, (RX87_SEND)(IsWindowUnicode(c) ? SendMessageW : SendMessageA));
        RestoreDC(k->dc, sv);
    }
    return TRUE;
}

/* WM_PRINT done the way DefWindowProc does it on the later systems; send
 * delivers WM_ERASEBKGND and WM_PRINTCLIENT to the level that answers */
LRESULT rexsh_print(HWND h, HDC dc, DWORD fl, RX87_SEND send)
{
    RECT wr, cr; POINT co; int sv;
    if (!dc) return 0;
    if (send == (RX87_SEND)SendMessageA) send = (RX87_SEND)rex_SendMessageA; else if (send == (RX87_SEND)SendMessageW) send = (RX87_SEND)rex_SendMessageW;      /* a DC goes with these (shimapi22.c, paint22) */
    if ((fl & RX_PRF_CHECKVISIBLE) && !IsWindowVisible(h)) return 0;
    GetWindowRect(h, &wr);
    GetClientRect(h, &cr);
    co.x = 0; co.y = 0; ClientToScreen(h, &co);
    co.x -= wr.left; co.y -= wr.top;                    /* the client area inside the window */
    sv = SaveDC(dc);
    if (fl & RX_PRF_NONCLIENT) {
        frame87(h, dc, &wr);
        {   POINT p; GetViewportOrgEx(dc, &p); SetViewportOrgEx(dc, p.x + co.x, p.y + co.y, NULL); }
        IntersectClipRect(dc, 0, 0, cr.right, cr.bottom);
    }
    if (fl & RX_PRF_ERASEBKGND) send(h, WM_ERASEBKGND, (WPARAM)dc, 0);
    if (fl & RX_PRF_CLIENT) send(h, RX_WM_PRINTCLIENT, (WPARAM)dc, (LPARAM)fl);
    if (fl & RX_PRF_CHILDREN) {
        RX87_KIDS k; k.parent = h; k.dc = dc; k.fl = fl;
        EnumChildWindows(h, kid87, (LPARAM)&k);
    }
    RestoreDC(dc, sv);
    return 0;
}

/* DefSubclassProc on NT 3.x: REXSHIM's (shimapi19.c), for WM_PRINT */
int rexsh_defsub_override(const char *name)
{
    return rexsh_nt3x87() && !rexl_ncmp(name, "DefSubclassProc");
}
