/* dibget.c: what GetDIBits gives for a 32-bit DIB section (selected or not) */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static FILE *o;
static void show(const char *w, int r, DWORD *p) { fprintf(o, "%-44s = %d err %lu : %08lx %08lx %08lx %08lx\n", w, r, GetLastError(), p[0], p[1], p[2], p[3]); fflush(o); }
int main(void)
{
    HDC sc = GetDC(NULL), m = CreateCompatibleDC(NULL), m2 = CreateCompatibleDC(sc); BITMAPINFO bi, b2; DWORD *px, all[16]; HBITMAP h, dd; HGDIOBJ old; BITMAP bm; DIBSECTION ds; int i, r;
    o = fopen("DIBGET.TXT", "w");
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 4; bi.bmiHeader.biHeight = 2; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    h = CreateDIBSection(m, &bi, DIB_RGB_COLORS, (void **)&px, NULL, 0);
    for (i = 0; i < 8; i++) px[i] = 0x40302010UL + 0x10000001UL * i;
    memset(&bm, 0, sizeof bm); r = GetObjectA(h, sizeof bm, &bm); fprintf(o, "GetObject %d: %ld x %ld, %d bpp, %d planes, bits %p\n", r, bm.bmWidth, bm.bmHeight, bm.bmBitsPixel, bm.bmPlanes, bm.bmBits);
    memset(&ds, 0, sizeof ds); r = GetObjectA(h, sizeof ds, &ds); fprintf(o, "GetObject DIBSECTION %d: height %ld size %lu comp %lu sizeimage %lu\n", r, ds.dsBmih.biHeight, ds.dsBmih.biSize, ds.dsBmih.biCompression, ds.dsBmih.biSizeImage);
#define T(what, dc, hh) memset(all, 0xEE, sizeof all); b2 = bi; b2.bmiHeader.biHeight = hh; SetLastError(0); r = GetDIBits(dc, h, 0, 2, all, &b2, DIB_RGB_COLORS); show(what, r, all);
    T("not selected, screen DC, bottom-up", sc, 2)
    T("not selected, screen DC, top-down", sc, -2)
    T("not selected, own memory DC, top-down", m, -2)
    old = SelectObject(m, h);
    T("selected in m, screen DC, top-down", sc, -2)
    T("selected in m, m, top-down", m, -2)
    T("selected in m, m, bottom-up", m, 2)
    T("selected in m, other memory DC, top-down", m2, -2)
    fprintf(o, "GetCurrentObject %p (h %p)\n", (void *)GetCurrentObject(m, OBJ_BITMAP), (void *)h);
    GetObjectA(GetCurrentObject(m, OBJ_BITMAP), sizeof bm, &bm); fprintf(o, "GetObject of it: %ld x %ld, %d bpp\n", bm.bmWidth, bm.bmHeight, bm.bmBitsPixel);
    /* BitBlt into a second section, alpha */
    { DWORD *q; HBITMAP h2 = CreateDIBSection(m2, &bi, DIB_RGB_COLORS, (void **)&q, NULL, 0); HGDIOBJ o2 = SelectObject(m2, h2); r = BitBlt(m2, 0, 0, 4, 2, m, 0, 0, SRCCOPY); GdiFlush(); show("BitBlt section to section", r, q); SelectObject(m2, o2); DeleteObject(h2); }
    /* screen-compatible bitmap: SetDIBits / GetDIBits with it selected and not */
    dd = CreateCompatibleBitmap(sc, 4, 2);
    { DWORD c[8]; for (i = 0; i < 8; i++) c[i] = 0x00F0E0D0UL - 0x00101010UL * i; b2 = bi; b2.bmiHeader.biHeight = -2; r = SetDIBits(sc, dd, 0, 2, c, &b2, DIB_RGB_COLORS); show("SetDIBits compatible (values given)", r, c);
      memset(all, 0xEE, sizeof all); r = GetDIBits(sc, dd, 0, 2, all, &b2, DIB_RGB_COLORS); show("  read back", r, all);
      { static const DWORD g[8] = { 0xC0C0C0UL, 0xD4D0C8UL, 0xE0E0E0UL, 0xF0F0F0UL, 0xA0A0A0UL, 0x909090UL, 0x606060UL, 0x404040UL }; r = SetDIBits(sc, dd, 0, 2, g, &b2, DIB_RGB_COLORS); memset(all, 0xEE, sizeof all); GetDIBits(sc, dd, 0, 2, all, &b2, DIB_RGB_COLORS); show("greys C0 D4 E0 F0 ->", r, all); show("greys A0 90 60 40 ->", r, all + 4); } }
    fclose(o); return 0;
}
