/*
 * msvfw32_screen.c - DrawDib's pictures to the screen
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * DrawDibDraw is what programs use to have a picture of many colours shown
 * well on a display of few: Windows' own one dithers.  Into a window it goes
 * REXDX.DLL's way to the screen (src/dx/dxscreen.c, as QUARTZ.DLL's pictures
 * do); into a bitmap, a printer or through a changed mapping GDI draws it.
 */
#include "quartz_screen.c"
#include "vfw.h"
#include "msvfw32_media.h"

static HWND plain_window(HDC dc)                        /* the window dc draws in, when a point is a pixel of its client area and nothing is clipped */
{
    HWND w = GetObjectType(dc) == OBJ_DC ? WindowFromDC(dc) : NULL; POINT o, c = {0, 0}, v, u; HRGN r; int k;
    if (!w || GetMapMode(dc) != MM_TEXT || !GetDCOrgEx(dc, &o) || !ClientToScreen(w, &c) || o.x != c.x || o.y != c.y) return NULL;
    if (!GetWindowOrgEx(dc, &v) || !GetViewportOrgEx(dc, &u) || v.x || v.y || u.x || u.y) return NULL;
    if (!(r = CreateRectRgn(0, 0, 0, 0))) return NULL;
    k = GetClipRgn(dc, r); DeleteObject(r);
    return k ? NULL : w;
}
BOOL rxv_draw(HDC dc, int x, int y, int w, int h, const BITMAPINFO *bi, const void *bits, int sx, int sy, int sw, int sh)
{
    RECT s, d; HWND wnd = w > 0 && h > 0 ? plain_window(dc) : NULL; int m, ok;
    if (wnd)
    {
        SetRect(&s, sx, sy, sx + sw, sy + sh); SetRect(&d, x, y, x + w, y + h);
        if (rxq_show(wnd, &bi->bmiHeader, bits, &s, &d)) return TRUE;
    }
    m = SetStretchBltMode(dc, COLORONCOLOR);
    if (bi->bmiHeader.biHeight > 0) sy = bi->bmiHeader.biHeight - sy - sh;         /* (counted from the first row there is) */
    ok = StretchDIBits(dc, x, y, w, h, sx, sy, sw, sh, bits, bi, DIB_RGB_COLORS, SRCCOPY) != (int)GDI_ERROR;
    SetStretchBltMode(dc, m);
    return ok;
}
