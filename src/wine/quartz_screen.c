/*
 * quartz_screen.c - the pictures of DirectShow's video renderer to the screen
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine's renderer hands every picture to StretchDIBits.  On a display of 16
 * or 256 colours GDI takes the nearest colour for each pixel then, and on
 * Windows NT 3.x every pixel is converted in the server.  REXDX.DLL's way to
 * the screen (src/dx/dxscreen.c, as OPENGL32.DLL has it too) mixes the
 * colours, scales, and copies only what has changed.
 */
#include "../dx/dxfmt.c"
#include "../dx/dxscreen.c"
#include "quartz_screen.h"

int rx_tracing;
extern int rn_dbg_level;                                          /* wdbg.c: REX_TRACE */
int rn_dbg_printf(int cls, const char *chan, const char *func, const char *fmt, ...);
static unsigned g_shown;
void *rx_alloc(DWORD n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
void rx_free(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }

/* a DIB (or its part src, counted from the picture's top) into dst of the window; 0: a format for GDI itself */
int rxq_show(HWND w, const BITMAPINFOHEADER *h, const BYTE *bits, const RECT *src, const RECT *dst)
{
    RXIMG m; const DWORD *mask = (const DWORD *)(h + 1); DWORD pal[256]; int i, n;

    if (h->biPlanes != 1 || (h->biCompression != BI_RGB && h->biCompression != BI_BITFIELDS)) return 0;
    switch (h->biBitCount) {
    case 32: m.fmt = RXF_X8R8G8B8; break;
    case 24: m.fmt = RXF_R8G8B8; break;
    case 16: m.fmt = h->biCompression == BI_BITFIELDS && mask[1] == 0x7E0 ? RXF_R5G6B5 : RXF_X1R5G5B5; break;
    case 8:
        m.fmt = RXF_P8; n = h->biClrUsed && h->biClrUsed < 256 ? (int)h->biClrUsed : 256; memset(pal, 0, sizeof pal);
        for (i = 0; i < n; i++) pal[i] = mask[i] & 0xFFFFFF;       /* (RGBQUADs) */
        break;
    default: return 0;
    }
    m.pal = pal; m.w = h->biWidth; m.h = h->biHeight < 0 ? -h->biHeight : h->biHeight; m.pitch = (m.w * h->biBitCount + 31) / 32 * 4;
    m.bits = (BYTE *)bits;
    if (h->biHeight > 0) { m.bits += m.pitch * (m.h - 1); m.pitch = -m.pitch; }     /* bottom up */
    rx_show(w, &m, src, dst, 0); g_shown++;
    return 1;
}
/* the last picture of the window once more (WM_PAINT); 0: it is not known here */
int rxq_repaint(HWND w)
{
    int ok = 0; HDC dc;
    lock();
    if (w == S.k.w && S.prevok && S.bm && (dc = GetDC(w)) != NULL) {
        HPALETTE op = S.bpp == 8 && S.hp ? SelectPalette(dc, S.hp, FALSE) : NULL;
        if (op) RealizePalette(dc);
        BitBlt(dc, S.k.x0, S.k.y0, S.bw, S.bh, S.mdc, 0, 0, SRCCOPY); S.whole = GetTickCount(); ok = 1;
        if (op) SelectPalette(dc, op, TRUE);
        ReleaseDC(w, dc);
    }
    unlock();
    return ok;
}
/* the last picture of the window into any DC, in place d (MCI's "update hdc"); 0: it is not known here */
int rxq_draw(HWND w, HDC dc, const RECT *d)
{
    int ok = 0; RECT c;
    lock();
    if (w == S.k.w && S.prevok && S.bm && GetClientRect(w, &c) && c.right > 0 && c.bottom > 0) {
        int dw = d->right - d->left, dh = d->bottom - d->top; HPALETTE op = S.bpp == 8 && S.hp ? SelectPalette(dc, S.hp, FALSE) : NULL;
        if (op) RealizePalette(dc);
        if (dw == c.right && dh == c.bottom) ok = BitBlt(dc, d->left + S.k.x0, d->top + S.k.y0, S.bw, S.bh, S.mdc, 0, 0, SRCCOPY);
        else {
            int m = SetStretchBltMode(dc, COLORONCOLOR);
            ok = StretchBlt(dc, d->left + MulDiv(S.k.x0, dw, c.right), d->top + MulDiv(S.k.y0, dh, c.bottom), MulDiv(S.bw, dw, c.right), MulDiv(S.bh, dh, c.bottom), S.mdc, 0, 0, S.bw, S.bh, SRCCOPY);
            SetStretchBltMode(dc, m);
        }
        if (op) SelectPalette(dc, op, TRUE);
    }
    unlock();
    return ok;
}
/* the window is gone, or shows something else now */
void rxq_forget(HWND w)
{
    lock(); if (w == S.k.w) { memset(&S.k, 0, sizeof S.k); S.prevok = 0; } unlock();
    if (g_shown && rn_dbg_level) rn_dbg_printf(1, "quartz", "rxq_forget", "%u pictures shown\n", g_shown);
    g_shown = 0;
}
