/* BFPR: what NT's GDI makes of BI_BITFIELDS pictures.  by ages2001 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static FILE *o;
typedef struct { BITMAPINFOHEADER h; DWORD m[4]; } BF;
static void hdr(BF *b, int bpp, DWORD comp, DWORD r, DWORD g, DWORD bl)
{ memset(b, 0, sizeof *b); b->h.biSize = sizeof b->h; b->h.biWidth = 4; b->h.biHeight = 1; b->h.biPlanes = 1; b->h.biBitCount = (WORD)bpp; b->h.biCompression = comp; b->m[0] = r; b->m[1] = g; b->m[2] = bl; }
static void show(HDC dc, HDC md, HBITMAP bm, const char *t, int ret)
{
    BF q; BYTE px[16]; int r, i; HGDIOBJ s = SelectObject(md, bm);
    fprintf(o, "%-26s ret %d  GetPixel", t, ret); for (i = 0; i < 4; i++) fprintf(o, " %06lX", GetPixel(md, i, 0)); SelectObject(md, s);
    hdr(&q, 24, BI_RGB, 0, 0, 0); memset(px, 0, sizeof px); r = GetDIBits(dc, bm, 0, 1, px, (BITMAPINFO *)&q, DIB_RGB_COLORS);
    fprintf(o, "  24:%d", r); for (i = 0; i < 4; i++) fprintf(o, " %02X%02X%02X", px[i * 3 + 2], px[i * 3 + 1], px[i * 3]); fprintf(o, "\n");
}
static void one(HDC dc, HDC md, const char *t, int bpp, DWORD comp, DWORD r, DWORD g, DWORD b, const void *px)
{
    BF h; HBITMAP bm = CreateCompatibleBitmap(dc, 4, 1); int ret; char n[64]; HGDIOBJ s;
    hdr(&h, bpp, comp, r, g, b); SetLastError(0);
    ret = SetDIBits(dc, bm, 0, 1, px, (BITMAPINFO *)&h, DIB_RGB_COLORS); sprintf(n, "%s SetDIBits", t); show(dc, md, bm, n, ret);
    s = SelectObject(md, bm); PatBlt(md, 0, 0, 4, 1, WHITENESS);
    ret = SetDIBitsToDevice(md, 0, 0, 4, 1, 0, 0, 0, 1, px, (BITMAPINFO *)&h, DIB_RGB_COLORS); SelectObject(md, s); sprintf(n, "%s ToDevice", t); show(dc, md, bm, n, ret);
    s = SelectObject(md, bm); PatBlt(md, 0, 0, 4, 1, WHITENESS);
    ret = StretchDIBits(md, 0, 0, 4, 1, 0, 0, 4, 1, px, (BITMAPINFO *)&h, DIB_RGB_COLORS, SRCCOPY); SelectObject(md, s); sprintf(n, "%s Stretch", t); show(dc, md, bm, n, ret);
    { BF q; DWORD d[4]; int i; hdr(&q, 0, 0, 0, 0, 0); ret = GetDIBits(dc, bm, 0, 1, NULL, (BITMAPINFO *)&q, DIB_RGB_COLORS); fprintf(o, "   header query %d: bits %d comp %ld", ret, q.h.biBitCount, q.h.biCompression);
      hdr(&q, 32, BI_BITFIELDS, 0, 0, 0); memset(d, 0, sizeof d); ret = GetDIBits(dc, bm, 0, 1, d, (BITMAPINFO *)&q, DIB_RGB_COLORS); fprintf(o, "; 32 BITFIELDS %d: masks %lX %lX %lX px", ret, q.m[0], q.m[1], q.m[2]); for (i = 0; i < 4; i++) fprintf(o, " %08lX", d[i]);
      hdr(&q, 16, BI_BITFIELDS, 0, 0, 0); memset(d, 0, sizeof d); ret = GetDIBits(dc, bm, 0, 1, d, (BITMAPINFO *)&q, DIB_RGB_COLORS); fprintf(o, "; 16 BITFIELDS %d: masks %lX %lX %lX px %08lX %08lX\n", ret, q.m[0], q.m[1], q.m[2], d[0], d[1]); }
    DeleteObject(bm);
}
int main(void)
{
    static const DWORD a[4] = { 0xFF0000, 0x00FF00, 0x0000FF, 0xFFFFFF }, b[4] = { 0x0000FF, 0x00FF00, 0xFF0000, 0xFFFFFF }, c[4] = { 0xFF000000UL, 0x00FF0000, 0x0000FF00, 0xFFFFFF00UL };
    static const WORD d[4] = { 0x7C00, 0x03E0, 0x001F, 0x7FFF }, e[4] = { 0xF800, 0x07E0, 0x001F, 0xFFFF };
    HDC dc = GetDC(NULL), md = CreateCompatibleDC(dc);
    o = fopen("BFPR.TXT", "w"); if (!o) return 1;
    fprintf(o, "expected in every line: 0000FF 00FF00 FF0000 FFFFFF (GetPixel), FF0000 00FF00 0000FF FFFFFF (24)\n");
    one(dc, md, "32 RGB", 32, BI_RGB, 0, 0, 0, a);
    one(dc, md, "32 BF std", 32, BI_BITFIELDS, 0xFF0000, 0x00FF00, 0x0000FF, a);
    one(dc, md, "32 BF bgr", 32, BI_BITFIELDS, 0x0000FF, 0x00FF00, 0xFF0000, b);
    one(dc, md, "32 BF rgbx", 32, BI_BITFIELDS, 0xFF000000UL, 0x00FF0000, 0x0000FF00, c);
    one(dc, md, "16 RGB", 16, BI_RGB, 0, 0, 0, d);
    one(dc, md, "16 BF 555", 16, BI_BITFIELDS, 0x7C00, 0x03E0, 0x001F, d);
    one(dc, md, "16 BF 565", 16, BI_BITFIELDS, 0xF800, 0x07E0, 0x001F, e);
    fclose(o); return 0;
}
