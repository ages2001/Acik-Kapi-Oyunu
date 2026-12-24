/* dibhdr.c: which bitmap headers GDI takes (sizes of later systems), with what result */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static FILE *o; typedef struct { DWORD d[40]; DWORD px[64]; } HX;
static const int SZ[] = { 40, 52, 56, 64, 108, 124 };
static void head(HX *x, int sz, int comp, int bpp) { BITMAPINFOHEADER *h = (BITMAPINFOHEADER *)x; memset(x, 0, sizeof *x); h->biSize = sz; h->biWidth = 4; h->biHeight = -2; h->biPlanes = 1; h->biBitCount = (WORD)bpp; h->biCompression = comp; if (comp == 3) { x->d[10] = 0xFF0000; x->d[11] = 0xFF00; x->d[12] = 0xFF; if (sz >= 56) x->d[13] = 0xFF000000UL; } if (sz >= 108) x->d[14] = 0x73524742UL; }
int main(void)
{
    HDC sc = GetDC(NULL), t = CreateCompatibleDC(sc); HBITMAP dd = CreateCompatibleBitmap(sc, 8, 8); int i, k; DWORD px[8]; HX x; BITMAPINFO *bi = (BITMAPINFO *)&x;
    o = fopen("DIBHDR.TXT", "w"); SelectObject(t, dd); for (i = 0; i < 8; i++) px[i] = 0xFF0000FFUL;
    for (k = 0; k < 2; k++) for (i = 0; i < 6; i++) {
        int comp = k ? 3 : 0, r; void *bits = NULL; HBITMAP b; DWORD e, all[16]; RECT rc; HBRUSH br; DIBSECTION ds;
#define P(w) fprintf(o, "  %s", w)
#define CLR SetRect(&rc, 0, 0, 8, 8); FillRect(t, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH));
        fprintf(o, "header %d comp %d:", SZ[i], comp);
        head(&x, SZ[i], comp, 32); SetLastError(0); b = CreateDIBSection(sc, bi, DIB_RGB_COLORS, &bits, NULL, 0); e = GetLastError(); memset(&ds, 0, sizeof ds); r = b ? GetObjectA(b, sizeof ds, &ds) : 0; fprintf(o, " CreateDIBSection %s e%lu (go %d size %lu comp %lu h %ld masks %lx %lx %lx)", b ? "ok" : "NULL", e, r, ds.dsBmih.biSize, ds.dsBmih.biCompression, ds.dsBmih.biHeight, ds.dsBitfields[0], ds.dsBitfields[1], ds.dsBitfields[2]); if (b) DeleteObject(b);
        head(&x, SZ[i], comp, 32); SetLastError(0); b = CreateDIBitmap(sc, (BITMAPINFOHEADER *)&x, CBM_INIT, px, bi, DIB_RGB_COLORS); e = GetLastError(); fprintf(o, "; CreateDIBitmap %s e%lu", b ? "ok" : "NULL", e); if (b) { memset(all, 0, sizeof all); GetBitmapBits(b, 4, all); fprintf(o, " %08lx", all[0]); DeleteObject(b); }
        CLR head(&x, SZ[i], comp, 32); SetLastError(0); r = SetDIBitsToDevice(t, 0, 0, 4, 2, 0, 0, 0, 2, px, bi, DIB_RGB_COLORS); fprintf(o, "; SetDIBitsToDevice %d e%lu %06lx", r, GetLastError(), GetPixel(t, 1, 1));
        CLR head(&x, SZ[i], comp, 32); SetLastError(0); r = StretchDIBits(t, 0, 0, 4, 2, 0, 0, 4, 2, px, bi, DIB_RGB_COLORS, SRCCOPY); fprintf(o, "; StretchDIBits %d e%lu %06lx", r, GetLastError(), GetPixel(t, 1, 1));
        CLR head(&x, SZ[i], comp, 32); b = CreateCompatibleBitmap(sc, 4, 2); SetLastError(0); r = SetDIBits(sc, b, 0, 2, px, bi, DIB_RGB_COLORS); fprintf(o, "; SetDIBits %d e%lu", r, GetLastError());
        head(&x, SZ[i], comp, 32); memset(all, 0xEE, sizeof all); SetLastError(0); r = GetDIBits(sc, b, 0, 2, all, bi, DIB_RGB_COLORS); fprintf(o, "; GetDIBits %d e%lu %08lx", r, GetLastError(), all[0]);
        head(&x, SZ[i], comp, 0); ((BITMAPINFOHEADER *)&x)->biBitCount = 0; SetLastError(0); r = GetDIBits(sc, b, 0, 0, NULL, bi, DIB_RGB_COLORS); fprintf(o, "; ask %d e%lu bpp %d comp %lu", r, GetLastError(), ((BITMAPINFOHEADER *)&x)->biBitCount, ((BITMAPINFOHEADER *)&x)->biCompression); DeleteObject(b);
        head(&x, SZ[i], comp, 32); memcpy((char *)&x + SZ[i] + (SZ[i] == 40 && comp ? 12 : 0), px, 32); SetLastError(0); br = CreateDIBPatternBrushPt(&x, DIB_RGB_COLORS); fprintf(o, "; PatternBrushPt %s e%lu", br ? "ok" : "NULL", GetLastError()); if (br) DeleteObject(br);
        fprintf(o, "\n"); fflush(o);
    }
    fclose(o); return 0;
}
