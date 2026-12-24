#include <windows.h>
#include <stdio.h>
#include <string.h>
/* does GetDIBits / SetDIBits / SetDIBitsToDevice / StretchDIBits honour a negative biHeight, with s and n too? */
static struct { BITMAPINFOHEADER h; RGBQUAD q[256]; } bi;
static BYTE buf[64 * 64 * 4];
static void hd(int w, int h, int bpp) { memset(&bi, 0, sizeof bi); bi.h.biSize = sizeof bi.h; bi.h.biWidth = w; bi.h.biHeight = h; bi.h.biPlanes = 1; bi.h.biBitCount = (WORD)bpp; }
static int white(int row, int bpp) { int st = (16 * bpp + 31) / 32 * 4; return buf[row * st] != 0; }
int main(void)
{
    static const int bpps[] = { 1, 4, 8, 16, 24, 32 };
    HDC s = GetDC(NULL), m = CreateCompatibleDC(s); HBITMAP b = CreateCompatibleBitmap(s, 16, 8), mono = CreateBitmap(16, 8, 1, 1, NULL); int i, k, r, t; HGDIOBJ o; RECT rc;
    for (t = 0; t < 2; t++) {
        HBITMAP x = t ? mono : b;
        o = SelectObject(m, x); PatBlt(m, 0, 0, 16, 8, BLACKNESS); PatBlt(m, 0, 0, 16, 2, WHITENESS); SelectObject(m, o); GdiFlush();       /* top two rows white */
        for (i = 0; i < 6; i++) for (k = 0; k < 2; k++) {
            hd(16, k ? -8 : 8, bpps[i]); memset(buf, 0x11, sizeof buf); r = GetDIBits(s, x, 0, 8, buf, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
            printf("%s GetDIBits %2d bits height %2d: %d rows, first row %s, last row %s, biHeight now %ld\n", t ? "mono" : "colour", bpps[i], k ? -8 : 8, r, white(0, bpps[i]) ? "white" : "black", white(7, bpps[i]) ? "white" : "black", bi.h.biHeight);
        }
        /* part: scan lines 0..2 */
        for (k = 0; k < 2; k++) { hd(16, k ? -8 : 8, 24); memset(buf, 0x11, sizeof buf); r = GetDIBits(s, x, 0, 3, buf, (BITMAPINFO *)&bi, DIB_RGB_COLORS); printf("  lines 0-2 height %2d: %d rows %s %s %s\n", k ? -8 : 8, r, white(0, 24) ? "white" : "black", white(1, 24) ? "white" : "black", white(2, 24) ? "white" : "black"); }
        for (k = 0; k < 2; k++) { hd(16, k ? -8 : 8, 24); memset(buf, 0x11, sizeof buf); r = GetDIBits(s, x, 5, 3, buf, (BITMAPINFO *)&bi, DIB_RGB_COLORS); printf("  lines 5-7 height %2d: %d rows %s %s %s\n", k ? -8 : 8, r, white(0, 24) ? "white" : "black", white(1, 24) ? "white" : "black", white(2, 24) ? "white" : "black"); }
    }
    /* the other direction */
    for (i = 0; i < 6; i++) for (k = 0; k < 2; k++) {
        int st = (16 * bpps[i] + 31) / 32 * 4;
        hd(16, k ? -8 : 8, bpps[i]); if (bpps[i] <= 8) { bi.q[(1 << bpps[i]) - 1].rgbRed = bi.q[(1 << bpps[i]) - 1].rgbGreen = bi.q[(1 << bpps[i]) - 1].rgbBlue = 255; }
        memset(buf, 0, sizeof buf); memset(buf, 0xFF, st * 2);   /* first two rows of the picture white */
        r = SetDIBits(s, b, 0, 8, buf, (BITMAPINFO *)&bi, DIB_RGB_COLORS); o = SelectObject(m, b); GdiFlush();
        printf("SetDIBits %2d bits height %2d: %d, top %06lX bottom %06lX", bpps[i], k ? -8 : 8, r, GetPixel(m, 1, 0), GetPixel(m, 1, 7));
        PatBlt(m, 0, 0, 16, 8, BLACKNESS); r = SetDIBitsToDevice(m, 0, 0, 16, 8, 0, 0, 0, 8, buf, (BITMAPINFO *)&bi, DIB_RGB_COLORS); GdiFlush();
        printf("; ToDevice %d, top %06lX bottom %06lX", r, GetPixel(m, 1, 0), GetPixel(m, 1, 7));
        PatBlt(m, 0, 0, 16, 8, BLACKNESS); r = StretchDIBits(m, 0, 0, 16, 8, 0, 0, 16, 8, buf, (BITMAPINFO *)&bi, DIB_RGB_COLORS, SRCCOPY); GdiFlush();
        printf("; Stretch %d, top %06lX bottom %06lX\n", r, GetPixel(m, 1, 0), GetPixel(m, 1, 7)); SelectObject(m, o);
    }
    (void)rc;
    return 0;
}
