/*
 * shimapi74.c - RetroExtender shim: bitmaps in static controls on
 *               Windows NT 3.x
 * by ages2001
 *
 * SS_BITMAP and STM_SETIMAGE / STM_GETIMAGE came with Windows 95 and NT 4.0.
 * The static control of NT 3.x ignores the message and draws nothing for
 * the style (measured: the Firefox 115 installer's welcome page on NT 3.1,
 * where InstallOptions creates a "STATIC" with SS_BITMAP and sends
 * STM_SETIMAGE - the control was there, 191 x 314, and stayed empty).
 *
 * REXSHIM's SendMessage (bound on NT 3.x, shimapi22.c) hands the two
 * messages here.  A static control of this process that is sent a bitmap is
 * subclassed once: from then on it keeps the bitmap handle, paints it (at
 * the top left corner, or centred with SS_CENTERIMAGE), takes the bitmap's
 * size unless SS_CENTERIMAGE or SS_REALSIZECONTROL says otherwise - as the
 * later systems do - and answers STM_GETIMAGE.  The bitmap stays the
 * caller's.  An icon sent with STM_SETIMAGE goes to STM_SETICON, which
 * NT 3.x has.
 */
#include <windows.h>
HANDLE rexsh_prop_get(HWND h, LPCSTR k);           /* shimapi91.c */
BOOL rexsh_prop_set(HWND h, LPCSTR k, HANDLE v);
HANDLE rexsh_prop_remove(HWND h, LPCSTR k);
#define GetPropA rexsh_prop_get
#define SetPropA rexsh_prop_set
#define RemovePropA rexsh_prop_remove
#include <string.h>
#include "rex.h"

#define RX_STM_SETICON   0x0170
#define RX_STM_GETICON   0x0171
#define RX_STM_SETIMAGE  0x0172
#define RX_STM_GETIMAGE  0x0173
#define RX_SS_REALSIZECONTROL 0x0040
#define RX_SS_CENTERIMAGE     0x0200

static const char P_IMG[] = "RexStaticImage", P_OLD[] = "RexStaticProc";

static void size74(HWND h, HBITMAP bm)
{
    BITMAP b; LONG st = GetWindowLongA(h, GWL_STYLE);
    if (!bm || (st & (RX_SS_CENTERIMAGE | RX_SS_REALSIZECONTROL))) return;
    if (GetObjectA(bm, sizeof b, &b) && b.bmWidth > 0 && b.bmHeight > 0)
        SetWindowPos(h, NULL, 0, 0, b.bmWidth, b.bmHeight, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}
static LRESULT CALLBACK proc74(HWND h, UINT m, WPARAM w, LPARAM l)
{
    WNDPROC old = (WNDPROC)GetPropA(h, P_OLD);
    HBITMAP bm = (HBITMAP)GetPropA(h, P_IMG);
    switch (m) {
    case RX_STM_SETIMAGE:
        if (w == IMAGE_BITMAP) {
            if (l) SetPropA(h, P_IMG, (HANDLE)l); else RemovePropA(h, P_IMG);
            size74(h, (HBITMAP)l);
            InvalidateRect(h, NULL, TRUE);
            return (LRESULT)bm;
        }
        break;
    case RX_STM_GETIMAGE:
        if (w == IMAGE_BITMAP) return (LRESULT)bm;
        break;
    case WM_ERASEBKGND:
        if (bm && !(GetWindowLongA(h, GWL_STYLE) & RX_SS_CENTERIMAGE)) return 1;
        break;
    case WM_PAINT:
        if (bm) {
            PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps), mem; BITMAP b; RECT rc; int x = 0, y = 0;
            if (dc && GetObjectA(bm, sizeof b, &b) && (mem = CreateCompatibleDC(dc)) != NULL) {
                HGDIOBJ prev = SelectObject(mem, bm);
                GetClientRect(h, &rc);
                if (GetWindowLongA(h, GWL_STYLE) & RX_SS_CENTERIMAGE) {
                    x = (rc.right - b.bmWidth) / 2; y = (rc.bottom - b.bmHeight) / 2;
                }
                BitBlt(dc, x, y, b.bmWidth, b.bmHeight, mem, 0, 0, SRCCOPY);
                SelectObject(mem, prev);
                DeleteDC(mem);
            }
            EndPaint(h, &ps);
            return 0;
        }
        break;
    case WM_NCDESTROY:
        RemovePropA(h, P_IMG); RemovePropA(h, P_OLD);
        if (old) SetWindowLongPtrA(h, -4 /* GWLP_WNDPROC */, (LONG_PTR)old);
        break;
    }
    return old ? CallWindowProcA(old, h, m, w, l) : DefWindowProcA(h, m, w, l);
}
/* SendMessage(h, m, w, l) on NT 3.x: 1 when the message was changed (an
 * icon through STM_SETIMAGE / STM_GETIMAGE); a static control that is sent
 * a bitmap is prepared here and then gets the message as it is */
int rexsh_static_image(HWND h, UINT *m, WPARAM *w, LPARAM *l)
{
    char cls[16]; DWORD pid = 0, v = GetVersion();
    if (*m != RX_STM_SETIMAGE && *m != RX_STM_GETIMAGE) return 0;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) return 0;
    if (!GetClassNameA(h, cls, sizeof cls) || lstrcmpiA(cls, "Static")) return 0;
    if (*w == IMAGE_ICON) {
        if (*m == RX_STM_SETIMAGE) { *m = RX_STM_SETICON; *w = (WPARAM)*l; *l = 0; }
        else { *m = RX_STM_GETICON; *w = 0; *l = 0; }
        return 1;
    }
    if (*w != IMAGE_BITMAP || *m != RX_STM_SETIMAGE || GetPropA(h, P_OLD)) return 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid != GetCurrentProcessId()) return 0;
    {
        LONG_PTR old = GetWindowLongPtrA(h, -4 /* GWLP_WNDPROC */);
        if (old && SetPropA(h, P_OLD, (HANDLE)old)) SetWindowLongPtrA(h, -4, (LONG_PTR)proc74);
    }
    return 0;
}
