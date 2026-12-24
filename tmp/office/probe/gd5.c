#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* large top-down pictures through NT 3.1's own SetDIBits, SetDIBitsToDevice, StretchDIBits: are the rows where they belong? */
static struct { BITMAPINFOHEADER h; RGBQUAD q[256]; } bi;
int main(void)
{
    static const int bpps[] = { 1, 4, 8, 24, 32 }; HDC s = GetDC(NULL), m = CreateCompatibleDC(s); int t, i, k, f, w = 600, h = 400;
    for (t = 0; t < 5; t++) for (k = 0; k < 2; k++) for (f = 0; f < 4; f++) {
        int bpp = bpps[t], st = (w * bpp + 31) / 32 * 4, r = 0, bad = 0, first = -1, part = f == 3; BYTE *p = (BYTE *)calloc(st, h); HBITMAP b = CreateCompatibleBitmap(s, w, h); HGDIOBJ o; static const char *nm[] = { "SetDIBits", "SetDIBitsToDevice", "StretchDIBits", "SetDIBitsToDevice in 4 parts" };
        /* row i: white where bit i of a counter, 16 columns at the left */
        for (i = 0; i < h; i++) { int row = k ? i : h - 1 - i, x, b2; for (b2 = 0; b2 < 16; b2++) if (((i * 2654 + 7) >> b2) & 1) for (x = b2 * 8; x < b2 * 8 + 8; x++) { BYTE *q = p + row * st; if (bpp == 1) q[x >> 3] |= 0x80 >> (x & 7); else if (bpp == 4) q[x >> 1] |= x & 1 ? 15 : 0xF0; else memset(q + x * (bpp / 8), 0xFF, bpp / 8); } }
        memset(&bi, 0, sizeof bi); bi.h.biSize = 40; bi.h.biWidth = w; bi.h.biHeight = k ? -h : h; bi.h.biPlanes = 1; bi.h.biBitCount = (WORD)bpp; if (bpp <= 8) { i = (1 << bpp) - 1; bi.q[i].rgbRed = bi.q[i].rgbGreen = bi.q[i].rgbBlue = 255; }
        if (f == 0) r = SetDIBits(s, b, 0, h, p, (BITMAPINFO *)&bi, 0);
        o = SelectObject(m, b);
        if (f == 1) r = SetDIBitsToDevice(m, 0, 0, w, h, 0, 0, 0, h, p, (BITMAPINFO *)&bi, 0);
        if (f == 2) r = StretchDIBits(m, 0, 0, w, h, 0, 0, w, h, p, (BITMAPINFO *)&bi, 0, SRCCOPY);
        if (part) for (i = r = 0; i < 4; i++) r += SetDIBitsToDevice(m, 0, 0, w, h, 0, 0, i * 100, 100, p + (k ? (3 - i) : i) * 100 * st, (BITMAPINFO *)&bi, 0);
        GdiFlush();
        for (i = 0; i < h; i++) { int b2, v = 0; for (b2 = 0; b2 < 16; b2++) if (GetPixel(m, b2 * 8 + 3, i)) v |= 1 << b2; if (v != ((i * 2654 + 7) & 0xFFFF)) { if (first < 0) first = i; bad++; } if (i == 20) i = 380; }
        printf("%-30s %2d bits, height %4d: %d rows, %d of 41 rows looked at wrong%s%d\n", nm[f], bpp, k ? -h : h, r, bad, bad ? ", first " : " ", first);
        SelectObject(m, o); DeleteObject(b); free(p);
    }
    return 0;
}
