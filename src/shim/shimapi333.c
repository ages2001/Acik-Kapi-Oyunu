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
#ifndef REXAPI
#define REXAPI
#endif

typedef struct { BITMAP bm; BITMAPINFOHEADER bh; DWORD f[3]; HANDLE sec; DWORD off; } DS333;                       /* DIBSECTION */
void rexsh_few9(const BYTE *top, long step, int w, int h, BYTE *o, DWORD ost, int ax, int ay, const DWORD **rgb);     /* shimapi17.c */

int rexsh_is_section(HDC dc, HBITMAP bm);                          /* shimapi17.c: one of REXSHIM's own DIB sections (NT 3.1, 95 ...) */
static int few333(HDC dc)                                         /* a display of 16 colours, or a bitmap in its format */
{
    static int n9 = -1; DWORD t; BITMAP b;
    /* Windows 9x, NT 3.5 - 4.0.  Not NT 3.1: its sections are REXSHIM's own (shimapi17.c), a bitmap of the display to GDI. What a
     * program put into one of 32 bits went to that bitmap alone, its pixels stayed 0 - every image list of 32 bits was empty (HWiNFO32's
     * toolbar and tree, ALPTEST); shimapi17.c chooses the colours there itself. */
    if (n9 < 0) { t = GetVersion(); n9 = (t & 0x80000000UL) != 0 || LOBYTE(LOWORD(t)) == 4 || (LOBYTE(LOWORD(t)) == 3 && HIBYTE(LOWORD(t)) >= 50); }
    if (!n9) return 0;
    if (GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES) != 4 || GetDeviceCaps(dc, TECHNOLOGY) != DT_RASDISPLAY) return 0;
    t = GetObjectType(dc);
    if (t == OBJ_DC) return 1;
    return t == OBJ_MEMDC && GetObjectA(GetCurrentObject(dc, OBJ_BITMAP), sizeof b, &b) && b.bmPlanes * b.bmBitsPixel == 4 && !b.bmBits && !rexsh_is_section(dc, NULL);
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
    if (!bi || !bits || !*bits || use != DIB_RGB_COLORS) return NULL;
    if (!(GetVersion() & 0x80000000UL) && bi->bmiHeader.biBitCount < 24) return NULL;       /* NT 3.5 - 4.0 choose well, but do not mix: a photograph becomes black and grey (FurMark's title) */
    if (bm) { HDC s; if (!GetObjectA(bm, sizeof ob, &ob) || ob.bmPlanes * ob.bmBitsPixel != 4 || ob.bmBits || rexsh_is_section(NULL, bm)) return NULL; s = GetDC(NULL); i = few333(s); ReleaseDC(NULL, s); if (!i) return NULL; }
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

/* The fourth byte of a 32-bit section.  Windows NT writes 0 there when a picture of other depth is copied into one; Windows 95 / 98
 * leave what was in a register (measured, src: 4 and 24 bits, and the display's own bitmaps: ff, c0, 80 ...).  Image lists take a
 * picture with something there for one with alpha: Notepad++'s toolbar had black squares.  Called after such a copy. */
void rexsh_nofourth9(HDC dc, HBITMAP bm, int x, int y, int w, int h)
{
    DS333 s; POINT p[2]; int i, k;
    if (!(GetVersion() & 0x80000000UL)) return;
    if (!bm) { if (!dc || GetObjectType(dc) != OBJ_MEMDC) return; bm = (HBITMAP)GetCurrentObject(dc, OBJ_BITMAP); }
    memset(&s, 0, sizeof s);
    if (!bm || GetObjectA(bm, sizeof s, &s) != (int)sizeof s || s.bm.bmBitsPixel != 32 || !s.bm.bmBits) return;
    if (dc) { p[0].x = x; p[0].y = y; p[1].x = x + w; p[1].y = y + h; LPtoDP(dc, p, 2); x = p[0].x < p[1].x ? p[0].x : p[1].x; w = p[0].x < p[1].x ? p[1].x - p[0].x : p[0].x - p[1].x; y = p[0].y < p[1].y ? p[0].y : p[1].y; h = p[0].y < p[1].y ? p[1].y - p[0].y : p[0].y - p[1].y; }
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (w > s.bm.bmWidth - x) w = s.bm.bmWidth - x;
    if (h > s.bm.bmHeight - y) h = s.bm.bmHeight - y;
    if (w <= 0 || h <= 0 || (long)w * h > 262144L) return;                       /* (a window's back buffer is none of an image list) */
    GdiFlush();
    for (i = 0; i < h; i++) {
        BYTE *q = (BYTE *)s.bm.bmBits + (SIZE_T)(s.bh.biHeight < 0 ? y + i : s.bm.bmHeight - 1 - y - i) * s.bm.bmWidthBytes + (SIZE_T)x * 4 + 3;
        for (k = 0; k < w; k++, q += 4) *q = 0;
    }
}
/* is what a DC copies from a picture of 32 bits (with an alpha channel of its own)? */
int rexsh_src32_9(HDC src) { BITMAP b; return src && GetObjectType(src) == OBJ_MEMDC && GetObjectA(GetCurrentObject(src, OBJ_BITMAP), sizeof b, &b) && b.bmBitsPixel == 32; }

/* From colour to one bit: a point becomes 1 where it has the source's background colour, 0 elsewhere - that is how a picture's mask is
 * made.  Windows 95 does so for its own bitmaps only: from a section every light point becomes 1 (measured natively, 8, 24 and 32
 * bits; Windows 98 is right).  Image lists with a mask colour lost their whole picture.  1: done here. */
int rexsh_mono95(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, DWORD rop)
{
    static int is = -1; DWORD v = GetVersion(); BITMAP d; DS333 s; HBITMAP bm; BITMAPINFO bi; struct { BITMAPINFOHEADER h; DWORD c[2]; } m; DWORD *t, bk, ost, k; BYTE *o; int i, r, same; POINT p;
    if (is < 0) is = (v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 4 && HIBYTE(LOWORD(v)) < 10;
    if (!is || w <= 0 || h <= 0 || GetObjectType(dc) != OBJ_MEMDC || GetObjectType(src) != OBJ_MEMDC || GetMapMode(src) != MM_TEXT || GetMapMode(dc) != MM_TEXT) return 0;
    if (!GetObjectA(GetCurrentObject(dc, OBJ_BITMAP), sizeof d, &d) || d.bmPlanes * d.bmBitsPixel != 1) return 0;
    bm = (HBITMAP)GetCurrentObject(src, OBJ_BITMAP); memset(&s, 0, sizeof s);
    if (GetObjectA(bm, sizeof s, &s) != (int)sizeof s || !s.bm.bmBits || s.bm.bmBitsPixel < 4) return 0;
    p.x = sx; p.y = sy; LPtoDP(src, &p, 1); sx = p.x; sy = p.y;
    if (sx < 0 || sy < 0 || sx + w > s.bm.bmWidth || sy + h > s.bm.bmHeight) return 0;
    ost = ((DWORD)w + 31) / 32 * 4;
    t = (DWORD *)VirtualAlloc(NULL, (DWORD)s.bm.bmWidth * (DWORD)h * 4 + ost * (DWORD)h, MEM_COMMIT, PAGE_READWRITE); if (!t) return 0;
    o = (BYTE *)(t + (DWORD)s.bm.bmWidth * (DWORD)h);
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = s.bm.bmWidth; bi.bmiHeader.biHeight = s.bm.bmHeight; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    GdiFlush();
    r = GetDIBits(src, bm, (UINT)(s.bm.bmHeight - sy - h), (UINT)h, t, &bi, DIB_RGB_COLORS);         /* (the bottom row first) */
    if (r == h) {
        COLORREF b = GetBkColor(src); DWORD mk = s.bm.bmBitsPixel == 16 ? 0xF8F8F8UL : 0xFFFFFFUL;
        bk = (GetRValue(b) << 16 | GetGValue(b) << 8 | GetBValue(b)) & mk;
        for (k = 0; k < (DWORD)h; k++) { const DWORD *q = t + k * (DWORD)s.bm.bmWidth + sx; for (i = 0; i < w; i++) if ((q[i] & mk) == bk) o[k * ost + (i >> 3)] |= (BYTE)(0x80 >> (i & 7)); }
        memset(&m, 0, sizeof m); m.h.biSize = sizeof m.h; m.h.biWidth = w; m.h.biHeight = h; m.h.biPlanes = 1; m.h.biBitCount = 1; m.c[1] = 0xFFFFFFUL;
        same = rop == SRCCOPY ? SetDIBitsToDevice(dc, x, y, (DWORD)w, (DWORD)h, 0, 0, 0, (UINT)h, o, (BITMAPINFO *)&m, DIB_RGB_COLORS) : StretchDIBits(dc, x, y, w, h, 0, 0, w, h, o, (BITMAPINFO *)&m, DIB_RGB_COLORS, rop);
        r = same > 0;
    } else r = 0;
    VirtualFree(t, 0, MEM_RELEASE);
    return r;
}

/* CreateBitmap(w, h, 1, 32, ...): what a program asks for that takes the screen for one of 32 bits (shimapi261.c) - a toolbar's own
 * image list does (NT 4.0: GoldWave 5.70).  Windows makes it, but a bitmap of another format than the display's can neither be drawn into nor shown
 * there: all toolbar pictures were black.  A section of 32 bits is what the rest of that view consists of. */
int rexsh_deep_view(void); HBITMAP rexsh_ros_bitmap(int w, int h);
REXAPI HBITMAP WINAPI rex_CreateBitmap(int w, int h, UINT planes, UINT bpp, const void *bits)
{
    HBITMAP b; HDC s; BITMAPINFO bi;
    if (planes * bpp != 32 || w <= 0 || h <= 0 || w > 8192 || h > 8192 || !rexsh_deep_view() || !(b = rexsh_ros_bitmap(w, h))) return CreateBitmap(w, h, planes, bpp, bits);
    if (bits) {
        memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        s = GetDC(NULL); SetDIBits(s, b, 0, (UINT)h, bits, &bi, DIB_RGB_COLORS); ReleaseDC(NULL, s);
    }
    return b;
}
REXAPI HBITMAP WINAPI rex_CreateBitmapIndirect(const BITMAP *b)
{
    if (!b || b->bmPlanes * b->bmBitsPixel != 32) return CreateBitmapIndirect(b);
    return rex_CreateBitmap(b->bmWidth, b->bmHeight, b->bmPlanes, b->bmBitsPixel, b->bmBits);
}
