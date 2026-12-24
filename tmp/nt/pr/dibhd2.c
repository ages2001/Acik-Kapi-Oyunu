/* dibhd2.c: GetDIBits with long headers; colour tables behind long headers; 16-bit masks; LoadImage of files */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static FILE *o; typedef struct { DWORD d[31]; DWORD c[320]; } HX;
static const int SZ[] = { 40, 52, 56, 108, 124 };
static HX x; static BITMAPINFO *bi = (BITMAPINFO *)&x; static BITMAPINFOHEADER *h = (BITMAPINFOHEADER *)&x;
static void head(int sz, int comp, int bpp) { memset(&x, 0, sizeof x); h->biSize = sz; h->biWidth = 4; h->biHeight = 2; h->biPlanes = 1; h->biBitCount = (WORD)bpp; h->biCompression = comp; if (comp == 3) { x.d[10] = bpp == 16 ? 0xF800 : 0xFF0000; x.d[11] = bpp == 16 ? 0x7E0 : 0xFF00; x.d[12] = bpp == 16 ? 0x1F : 0xFF; if (sz >= 56) x.d[13] = bpp == 16 ? 0 : 0xFF000000UL; } if (sz >= 108) x.d[14] = 0x73524742UL; if (bpp <= 8) { DWORD *c = (DWORD *)((char *)&x + sz); int i; for (i = 0; i < 1 << bpp; i++) c[i] = i == 1 ? 0xFF0000 : i == 2 ? 0x00FF00 : i == 3 ? 0x0000FF : 0; } }
int main(void)
{
    HDC sc = GetDC(NULL), t = CreateCompatibleDC(sc); HBITMAP dd = CreateCompatibleBitmap(sc, 8, 8), w = CreateCompatibleBitmap(sc, 4, 2); int i, k; HGDIOBJ old; RECT rc; BYTE px[64];
    o = fopen("DIBHD2.TXT", "w");
    old = SelectObject(t, w); PatBlt(t, 0, 0, 4, 2, WHITENESS); SetPixel(t, 1, 1, RGB(255, 0, 0)); SelectObject(t, old); SelectObject(t, dd);
    for (k = 0; k < 2; k++) for (i = 0; i < 5; i++) {
        DWORD all[16]; int r; head(SZ[i], k ? 3 : 0, 32); memset(all, 0xEE, sizeof all); SetLastError(0); r = GetDIBits(sc, w, 0, 2, all, bi, DIB_RGB_COLORS);
        fprintf(o, "GetDIBits header %d comp %d -> %d e%lu: %08lx %08lx %08lx %08lx (header after: size %lu comp %lu bpp %d)\n", SZ[i], k ? 3 : 0, r, GetLastError(), all[0], all[1], all[2], all[4], h->biSize, h->biCompression, h->biBitCount);
    }
    for (i = 0; i < 5; i++) { int r; DWORD c[4]; head(SZ[i], 0, 8); memset(&((char *)&x)[SZ[i]], 0x77, 1024); memset(px, 0xEE, sizeof px); r = GetDIBits(sc, w, 0, 2, px, bi, DIB_RGB_COLORS); memcpy(c, (char *)&x + SZ[i], 16); fprintf(o, "GetDIBits 8 bpp header %d -> %d: %02x %02x table %08lx %08lx %08lx %08lx\n", SZ[i], r, px[0], px[1], c[0], c[1], c[2], c[3]); }
    memset(px, 0, sizeof px); px[0] = 1; px[1] = 2; px[2] = 3; px[4] = 1; px[5] = 2; px[6] = 3;
    for (i = 0; i < 5; i++) {
        int r; HBITMAP b; void *bits; SetRect(&rc, 0, 0, 8, 8); FillRect(t, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH));
        head(SZ[i], 0, 8); r = SetDIBitsToDevice(t, 0, 0, 4, 2, 0, 0, 0, 2, px, bi, DIB_RGB_COLORS); fprintf(o, "8 bpp header %d: ToDevice %d %06lx %06lx %06lx", SZ[i], r, GetPixel(t, 0, 0), GetPixel(t, 1, 0), GetPixel(t, 2, 0));
        FillRect(t, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH)); r = StretchDIBits(t, 0, 0, 4, 2, 0, 0, 4, 2, px, bi, DIB_RGB_COLORS, SRCCOPY); fprintf(o, "; Stretch %d %06lx %06lx %06lx", r, GetPixel(t, 0, 0), GetPixel(t, 1, 0), GetPixel(t, 2, 0));
        b = CreateDIBSection(sc, bi, DIB_RGB_COLORS, &bits, NULL, 0); if (b) { HDC m = CreateCompatibleDC(sc); memcpy(bits, px, 8); SelectObject(m, b); fprintf(o, "; section %06lx %06lx %06lx", GetPixel(m, 0, 0), GetPixel(m, 1, 0), GetPixel(m, 2, 0)); DeleteDC(m); DeleteObject(b); } else fprintf(o, "; section NULL");
        b = CreateDIBitmap(sc, h, CBM_INIT, px, bi, DIB_RGB_COLORS); if (b) { HDC m = CreateCompatibleDC(sc); SelectObject(m, b); fprintf(o, "; DIBitmap %06lx %06lx %06lx", GetPixel(m, 0, 0), GetPixel(m, 1, 0), GetPixel(m, 2, 0)); DeleteDC(m); DeleteObject(b); } else fprintf(o, "; DIBitmap NULL");
        r = SetDIBits(sc, w, 0, 2, px, bi, DIB_RGB_COLORS); fprintf(o, "; SetDIBits %d\n", r);
    }
    for (i = 0; i < 5; i++) {
        HBITMAP b; void *bits; WORD p16[8]; int r, j; for (j = 0; j < 8; j++) p16[j] = 0xF81F; head(SZ[i], 3, 16); b = CreateDIBSection(sc, bi, DIB_RGB_COLORS, &bits, NULL, 0); fprintf(o, "565 header %d: section %s", SZ[i], b ? "ok" : "NULL"); if (b) { DIBSECTION ds; HDC m = CreateCompatibleDC(sc); GetObjectA(b, sizeof ds, &ds); memcpy(bits, p16, 16); SelectObject(m, b); fprintf(o, " %06lx (comp %lu masks %lx %lx %lx), like it: ", GetPixel(m, 0, 0), ds.dsBmih.biCompression, ds.dsBitfields[0], ds.dsBitfields[1], ds.dsBitfields[2]); { HBITMAP q = CreateCompatibleBitmap(m, 4, 4); fprintf(o, "%s", q ? "ok" : "NULL"); if (q) { DIBSECTION d2; HDC m2 = CreateCompatibleDC(sc); GetObjectA(q, sizeof d2, &d2); SelectObject(m2, q); BitBlt(m2, 0, 0, 4, 2, m, 0, 0, SRCCOPY); fprintf(o, " %06lx (comp %lu masks %lx %lx %lx)", GetPixel(m2, 0, 0), d2.dsBmih.biCompression, d2.dsBitfields[0], d2.dsBitfields[1], d2.dsBitfields[2]); DeleteDC(m2); DeleteObject(q); } } DeleteDC(m); DeleteObject(b); }
        FillRect(t, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH)); r = SetDIBitsToDevice(t, 0, 0, 4, 2, 0, 0, 0, 2, p16, bi, DIB_RGB_COLORS); fprintf(o, "; ToDevice %d %06lx", r, GetPixel(t, 0, 0)); r = SetDIBits(sc, w, 0, 2, p16, bi, DIB_RGB_COLORS); fprintf(o, "; SetDIBits %d\n", r);
    }
    { HBITMAP b; void *bits; head(40, 0, 32); h->biHeight = -2; b = CreateDIBSection(sc, bi, DIB_RGB_COLORS, &bits, NULL, 0); if (b) { DIBSECTION ds; GetObjectA(b, sizeof ds, &ds); fprintf(o, "top-down section: GetObject height %ld bits %p (own %p)\n", ds.dsBmih.biHeight, ds.dsBm.bmBits, bits); } }
    fclose(o); return 0;
}
