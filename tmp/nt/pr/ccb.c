/* ccb.c: CreateCompatibleBitmap for a memory DC with a DIB section in it */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static FILE *o;
static void bmp(const char *w, HBITMAP b) { DIBSECTION d; int r; memset(&d, 0, sizeof d); r = b ? GetObjectA(b, sizeof d, &d) : 0; fprintf(o, "%-46s: %p err %lu GetObject %d: %ld x %ld %d planes %d bpp bits %p\n", w, (void *)b, GetLastError(), r, d.dsBm.bmWidth, d.dsBm.bmHeight, d.dsBm.bmPlanes, d.dsBm.bmBitsPixel, d.dsBm.bmBits); fflush(o); }
int main(void)
{
    BITMAPINFO bi; DWORD *px; HBITMAP h, b; HDC sc = GetDC(NULL), m, t, n; int q, bpp; static const int B[] = { 32, 24, 16, 8, 4, 1 };
    o = fopen("CCB.TXT", "w");
    for (q = 0; q < 6; q++) {
        struct { BITMAPINFOHEADER h; RGBQUAD c[256]; } x; char w[80];
        bpp = B[q]; memset(&x, 0, sizeof x); x.h.biSize = 40; x.h.biWidth = 16; x.h.biHeight = 16; x.h.biPlanes = 1; x.h.biBitCount = (WORD)bpp; { int i; for (i = 0; i < 256; i++) x.c[i].rgbRed = x.c[i].rgbGreen = x.c[i].rgbBlue = (BYTE)i; }
        m = CreateCompatibleDC(NULL); h = CreateDIBSection(m, (BITMAPINFO *)&x, DIB_RGB_COLORS, (void **)&px, NULL, 0); SelectObject(m, h);
        SetLastError(0); b = CreateCompatibleBitmap(m, 16, 16); sprintf(w, "%d-bit section selected, of the memory DC", bpp); bmp(w, b);
        SetLastError(0); n = CreateCompatibleDC(m); fprintf(o, "    CreateCompatibleDC %p err %lu BITSPIXEL %d PLANES %d\n", (void *)n, GetLastError(), GetDeviceCaps(m, BITSPIXEL), GetDeviceCaps(m, PLANES));
        if (n && b) { HGDIOBJ p; SetLastError(0); p = SelectObject(n, b); fprintf(o, "    select it: %p err %lu\n", (void *)p, GetLastError()); SelectObject(n, p); }
        SetLastError(0); b = CreateCompatibleBitmap(sc, 16, 16); n = CreateCompatibleDC(m); { HGDIOBJ p = SelectObject(n, b); int r; DWORD e = GetLastError(); r = StretchBlt(n, 0, 0, 16, 16, m, 0, 0, 16, 16, SRCCOPY); fprintf(o, "    screen's bitmap in a DC like it: %p err %lu; StretchBlt %d err %lu\n", (void *)p, e, r, GetLastError()); }
    }
    m = CreateCompatibleDC(NULL); SetLastError(0); bmp("empty memory DC", CreateCompatibleBitmap(m, 16, 16));
    t = CreateCompatibleDC(sc); SelectObject(t, CreateCompatibleBitmap(sc, 8, 8)); SetLastError(0); bmp("memory DC with a screen bitmap", CreateCompatibleBitmap(t, 16, 16)); bmp("screen DC", CreateCompatibleBitmap(sc, 16, 16));
    fclose(o); return 0;
}
