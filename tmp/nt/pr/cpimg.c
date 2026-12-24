/* cpimg.c: CopyImage of bitmaps: sections of all depths, compatible ones, with and without LR_CREATEDIBSECTION, other sizes */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static FILE *o; static HDC sc;
static COLORREF pix(HBITMAP b, int x, int y) { HDC m = CreateCompatibleDC(sc); HGDIOBJ p = SelectObject(m, b); COLORREF c = p ? GetPixel(m, x, y) : 0xEEEEEEEE; if (p) SelectObject(m, p); DeleteDC(m); return c; }
int main(void)
{
    static const int B[] = { 32, 24, 16, 8, 4, 1, 0 }; static const UINT F[] = { 0, 0x2000, 4, 0x2004, 1 }; int q, f, s;
    o = fopen("CPIMG.TXT", "w"); sc = GetDC(NULL);
    for (q = 0; q < 7; q++) for (f = 0; f < 5; f++) for (s = 0; s < 2; s++) {
        struct { BITMAPINFOHEADER h; RGBQUAD c[256]; } x; HBITMAP b, r; void *px = NULL; int i, g; DIBSECTION ds; HDC m; HGDIOBJ p;
        memset(&x, 0, sizeof x); x.h.biSize = 40; x.h.biWidth = 16; x.h.biHeight = 8; x.h.biPlanes = 1; x.h.biBitCount = (WORD)B[q]; for (i = 0; i < 256; i++) x.c[i].rgbRed = x.c[i].rgbGreen = x.c[i].rgbBlue = (BYTE)i; x.c[1].rgbRed = 255;
        b = B[q] ? CreateDIBSection(sc, (BITMAPINFO *)&x, DIB_RGB_COLORS, &px, NULL, 0) : CreateCompatibleBitmap(sc, 16, 8);
        m = CreateCompatibleDC(sc); p = SelectObject(m, b); PatBlt(m, 0, 0, 16, 8, WHITENESS); SetPixel(m, 2, 2, RGB(255, 0, 0)); GdiFlush(); if (B[q] == 32) for (i = 0; i < 128; i++) ((DWORD *)px)[i] |= 0x80000000UL; SelectObject(m, p); DeleteDC(m);
        SetLastError(0); r = (HBITMAP)CopyImage(b, IMAGE_BITMAP, s ? 32 : 0, s ? 16 : 0, F[f]);
        memset(&ds, 0, sizeof ds); g = r ? GetObjectA(r, sizeof ds, &ds) : 0;
        fprintf(o, "%2d bits, flags %04x, %s: %s err %lu GetObject %d %ldx%ld %d bpp bits %p", B[q], F[f], s ? "32x16" : "same ", r == b ? "ITSELF" : r ? "a copy" : "NULL", GetLastError(), g, ds.dsBm.bmWidth, ds.dsBm.bmHeight, ds.dsBm.bmBitsPixel, ds.dsBm.bmBits);
        if (r) { fprintf(o, " pixels %06lx %06lx", pix(r, 0, 0), pix(r, s ? 4 : 2, s ? 4 : 2)); if (ds.dsBm.bmBits && ds.dsBm.bmBitsPixel == 32) fprintf(o, " raw %08lx", *(DWORD *)ds.dsBm.bmBits); }
        fprintf(o, "\n"); fflush(o);
    }
    fclose(o); return 0;
}
