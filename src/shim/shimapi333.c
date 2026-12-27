/*
 * shimapi333.c - RetroExtender shim, batch 333: pictures onto a display of 16 colours, on Windows 95 / 98 / ME
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * BitBlt from a section of 24 or 32 bits to the screen, or to a bitmap in its
 * format, makes the VGA driver of Windows 9x look for the nearest of its
 * colours for every point.  A program that draws its window as one picture and
 * copies that behind each of its labels (CrystalDiskInfo, 672 x 480 points
 * about fifty times) needed ten minutes for it on Windows 98 (measured in a
 * virtual machine; its time was spent in the driver, called by this BitBlt).
 * With the VGA driver is how a new installation starts.
 *
 * REXSHIM looks the colours up in the table it has for Windows NT 3.1
 * (shimapi17.c: each colour is looked for once; photographs are mixed from the
 * sixteen, fewpic.h) and hands the driver a picture of 4 bits with its own
 * colours.  On a display of more colours nothing is done here.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

typedef struct { BITMAP bm; BITMAPINFOHEADER bh; DWORD f[3]; HANDLE sec; DWORD off; } DS333;                       /* DIBSECTION */
void rexsh_few9(const BYTE *top, long step, int w, int h, BYTE *o, DWORD ost, int ax, int ay, const DWORD **rgb);     /* shimapi17.c */

static int few333(HDC dc)                                         /* a display of 16 colours, or a bitmap in its format */
{
    static int n9 = -1; DWORD t; BITMAP b;
    if (n9 < 0) n9 = (GetVersion() & 0x80000000UL) != 0;
    if (!n9) return 0;
    if (GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES) != 4 || GetDeviceCaps(dc, TECHNOLOGY) != DT_RASDISPLAY) return 0;
    t = GetObjectType(dc);
    if (t == OBJ_DC) return 1;
    return t == OBJ_MEMDC && GetObjectA(GetCurrentObject(dc, OBJ_BITMAP), sizeof b, &b) && b.bmPlanes * b.bmBitsPixel == 4 && !b.bmBits;
}
/* 1: done; 0: the system's way */
int rexsh_blit9(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, DWORD rop)
{
    DS333 s; POINT p; BYTE *t = NULL, *o; const BYTE *top; long step; DWORD ost; int i, k, r; struct { BITMAPINFOHEADER h; DWORD c[16]; } bi; const DWORD *rgb;
    if (w <= 0 || h <= 0 || (rop != SRCCOPY && rop != SRCPAINT && rop != SRCAND && rop != SRCINVERT) || !few333(dc) || GetObjectType(src) != OBJ_MEMDC || GetMapMode(dc) != MM_TEXT || GetMapMode(src) != MM_TEXT) return 0;
    memset(&s, 0, sizeof s);
    if (GetObjectA(GetCurrentObject(src, OBJ_BITMAP), sizeof s, &s) != (int)sizeof s || !s.bm.bmBits || (s.bm.bmBitsPixel != 32 && s.bm.bmBitsPixel != 24) || s.bh.biCompression != BI_RGB) return 0;
    p.x = sx; p.y = sy; LPtoDP(src, &p, 1);
    if (p.x < 0 || p.y < 0 || p.x + w > s.bm.bmWidth || p.y + h > s.bm.bmHeight) return 0;
    step = s.bh.biHeight < 0 ? s.bm.bmWidthBytes : -s.bm.bmWidthBytes;
    top = (const BYTE *)s.bm.bmBits + (s.bh.biHeight < 0 ? (long)p.y : (long)s.bm.bmHeight - 1 - p.y) * s.bm.bmWidthBytes + p.x * (s.bm.bmBitsPixel / 8);
    ost = ((DWORD)w + 7) / 8 * 4;
    o = (BYTE *)VirtualAlloc(NULL, ost * (DWORD)h + (s.bm.bmBitsPixel == 24 ? (DWORD)w * (DWORD)h * 4 : 0), MEM_COMMIT, PAGE_READWRITE);
    if (!o) return 0;
    if (s.bm.bmBitsPixel == 24) {
        t = o + ost * (DWORD)h;
        for (k = 0; k < h; k++) { const BYTE *q = top + (long)k * step; DWORD *d = (DWORD *)t + (DWORD)k * (DWORD)w; for (i = 0; i < w; i++, q += 3) d[i] = q[0] | (DWORD)q[1] << 8 | (DWORD)q[2] << 16; }
        top = t; step = (long)w * 4;
    }
    p.x = x; p.y = y; LPtoDP(dc, &p, 1);
    rexsh_few9(top + (long)(h - 1) * step, -step, w, h, o, ost, p.x, p.y, &rgb);            /* (bottom row first, as every driver takes it) */
    memset(&bi, 0, sizeof bi); bi.h.biSize = sizeof bi.h; bi.h.biWidth = w; bi.h.biHeight = h; bi.h.biPlanes = 1; bi.h.biBitCount = 4; bi.h.biSizeImage = ost * (DWORD)h; for (i = 0; i < 16; i++) bi.c[i] = rgb[i];
    if (rop == SRCCOPY) r = SetDIBitsToDevice(dc, x, y, (DWORD)w, (DWORD)h, 0, 0, 0, (UINT)h, o, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
    else r = StretchDIBits(dc, x, y, w, h, 0, 0, w, h, o, (BITMAPINFO *)&bi, DIB_RGB_COLORS, rop);                       /* (a picture with a mask) */
    VirtualFree(o, 0, MEM_RELEASE);
    return r != 0;
}

/* The same for the pictures a program hands to GDI itself (CreateDIBitmap, SetDIBits, StretchDIBits, SetDIBitsToDevice, LoadBitmap).
 * Windows 95 / 98 take the nearest colour by numbers: light grey becomes white, dark grey light grey, and the small pictures of a
 * toolbar go pale (Notepad++, measured on Windows 98).  Here the colour is chosen as on Windows NT (look17 in shimapi17.c: the one
 * that looks most alike).  The picture keeps its size and the order of its rows, so the caller hands the answer on in its place;
 * f->mem is freed afterwards.  NULL: it stays as it is. */
typedef struct { BITMAPINFOHEADER h; DWORD c[16]; void *mem; } FEW333;
const BITMAPINFO *rexsh_few9dib(HDC dc, HBITMAP bm, const BITMAPINFO *bi, const void **bits, UINT rows, UINT use, FEW333 *f)
{
    static const DWORD V[16] = { 0, 0x800000UL, 0x008000UL, 0x808000UL, 0x000080UL, 0x800080UL, 0x008080UL, 0x808080UL, 0xC0C0C0UL, 0xFF0000UL, 0x00FF00UL, 0xFFFF00UL, 0x0000FFUL, 0xFF00FFUL, 0x00FFFFUL, 0xFFFFFFUL };
    const BITMAPINFOHEADER *b; const DWORD *c, *rgb; int w, x, i, k, bpp; DWORD y, n, st, ost, cn, *t; BYTE *o; BITMAP ob;
    f->mem = NULL;
    if (!(GetVersion() & 0x80000000UL) || !bi || !bits || !*bits || use != DIB_RGB_COLORS) return NULL;
    if (bm) { HDC s; if (!GetObjectA(bm, sizeof ob, &ob) || ob.bmPlanes * ob.bmBitsPixel != 4 || ob.bmBits) return NULL; s = GetDC(NULL); i = few333(s); ReleaseDC(NULL, s); if (!i) return NULL; }
    else if (!few333(dc)) return NULL;
    b = &bi->bmiHeader; if (b->biSize < sizeof *b || b->biCompression != BI_RGB) return NULL;
    w = (int)b->biWidth; bpp = b->biBitCount; n = rows;
    if ((bpp != 4 && bpp != 8 && bpp != 24 && bpp != 32) || w <= 0 || !n || w > 4096 || n > 4096) return NULL;
    c = (const DWORD *)((const BYTE *)b + b->biSize); cn = bpp > 8 ? 0 : b->biClrUsed && b->biClrUsed < (1UL << bpp) ? b->biClrUsed : 1UL << bpp;
    if (bpp == 4) { for (i = 0; i < (int)cn; i++) { for (k = 0; k < 16 && V[k] != (c[i] & 0xFFFFFFUL); k++) ; if (k == 16) break; } if (i == (int)cn) return NULL; }      /* the sixteen themselves */
    st = ((DWORD)w * (DWORD)bpp + 31) / 32 * 4; ost = ((DWORD)w + 7) / 8 * 4;
    t = (DWORD *)VirtualAlloc(NULL, (DWORD)w * n * 4 + ost * n, MEM_COMMIT, PAGE_READWRITE); if (!t) return NULL;
    o = (BYTE *)(t + (DWORD)w * n);
    for (y = 0; y < n; y++) {
        const BYTE *p = (const BYTE *)*bits + y * st; DWORD *d = t + y * (DWORD)w;
        if (bpp == 32) for (x = 0; x < w; x++) d[x] = ((const DWORD *)p)[x] & 0xFFFFFFUL;
        else if (bpp == 24) for (x = 0; x < w; x++, p += 3) d[x] = p[0] | (DWORD)p[1] << 8 | (DWORD)p[2] << 16;
        else for (x = 0; x < w; x++) { DWORD v = bpp == 8 ? p[x] : x & 1 ? p[x >> 1] & 15 : p[x >> 1] >> 4; d[x] = v < cn ? c[v] & 0xFFFFFFUL : 0; }
    }
    rexsh_few9((const BYTE *)t, (long)w * 4, w, (int)n, o, ost, 0, 0, &rgb);
    memset(&f->h, 0, sizeof f->h); f->h.biSize = sizeof f->h; f->h.biWidth = w; f->h.biHeight = b->biHeight; f->h.biPlanes = 1; f->h.biBitCount = 4; f->h.biSizeImage = ost * n;
    f->h.biXPelsPerMeter = b->biXPelsPerMeter; f->h.biYPelsPerMeter = b->biYPelsPerMeter;
    for (i = 0; i < 16; i++) f->c[i] = rgb[i];
    f->mem = t; *bits = o;
    return (const BITMAPINFO *)&f->h;
}
int rexsh_fewscreen9(void) { HDC s = GetDC(NULL); int r = few333(s); ReleaseDC(NULL, s); return r; }
