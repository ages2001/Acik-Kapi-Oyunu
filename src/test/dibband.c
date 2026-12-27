/* dibband.c - do big DIBs, top row first and bottom row first, come and go with their rows in order?   by the Retro Driver Consortium (initial development: ages2001)
 * Each row has its number as its colour (5 bits each of green and red); the runs of rows are written down. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static FILE *o; static int bad;
static DWORD col(int y) { return (DWORD)(((y >> 5) & 31) << 19) | (DWORD)((y & 31) << 11); }
static int row(DWORD c) { return (int)(((c >> 19) & 31) << 5 | ((c >> 11) & 31)); }
static void init(BITMAPINFO *b, int w, int h) { memset(b, 0, sizeof *b); b->bmiHeader.biSize = 40; b->bmiHeader.biWidth = w; b->bmiHeader.biHeight = h; b->bmiHeader.biPlanes = 1; b->bmiHeader.biBitCount = 32; }
static void runs(const char *what, const int *r, int h, int ret)
{
    int y, s; fprintf(o, "%-46s returned %4d:", what, ret);
    for (y = 0; y < h; y = s) { for (s = y + 1; s < h && r[s] == r[s - 1] + 1; s++) ; fprintf(o, " %d-%d=%d", y, s - 1, r[y]); if (y || r[0] || s < h) bad++; }
    fprintf(o, "\n");
}
static void slow(HDC m, int *r, int h) { int y; for (y = 0; y < h; y++) { COLORREF c = GetPixel(m, 3, y); r[y] = row(((c & 255) << 16) | (c & 0xFF00) | ((c >> 16) & 255)); } }
int main(int c, char **v)
{
    static const int W[] = { 379, 100, 800 }; int k, x, y, w, h = 148, r[600], n; HDC s = GetDC(NULL), m = CreateCompatibleDC(s); HBITMAP b, was; BITMAPINFO i; DWORD *p;
    o = fopen(c > 1 ? v[1] : "BAND.TXT", "w"); if (!o) return 1; fprintf(o, "%d bits\n", GetDeviceCaps(s, BITSPIXEL) * GetDeviceCaps(s, PLANES));
    for (k = 0; k < 3; k++) {
        if (k == 2) h = 400;
        w = W[k]; fprintf(o, "-- %d x %d\n", w, h); b = CreateCompatibleBitmap(s, w, h); p = malloc((size_t)w * h * 4);
        for (n = 0; n < 2; n++) {                       /* 0: the top row first, 1: the bottom row first */
            init(&i, w, n ? h : -h); for (y = 0; y < h; y++) for (x = 0; x < w; x++) p[(n ? h - 1 - y : y) * w + x] = col(y);
            x = SetDIBits(s, b, 0, h, p, &i, DIB_RGB_COLORS); was = SelectObject(m, b); slow(m, r, h); SelectObject(m, was); runs(n ? "SetDIBits, bottom first" : "SetDIBits, top first", r, h, x);
        }
        for (n = 0; n < 2; n++) {                       /* (the bitmap is right now, or was right in the last line) */
            init(&i, w, n ? h : -h); memset(p, 0, (size_t)w * h * 4); x = GetDIBits(s, b, 0, h, p, &i, DIB_RGB_COLORS);
            for (y = 0; y < h; y++) r[y] = row(p[(n ? h - 1 - y : y) * w + 3]); runs(n ? "GetDIBits, bottom first" : "GetDIBits, top first", r, h, x);
        }
        was = SelectObject(m, b);
        for (n = 0; n < 2; n++) {
            init(&i, w, n ? h : -h); for (y = 0; y < h; y++) for (x = 0; x < w; x++) p[(n ? h - 1 - y : y) * w + x] = col(y);
            PatBlt(m, 0, 0, w, h, WHITENESS); x = SetDIBitsToDevice(m, 0, 0, w, h, 0, 0, 0, h, p, &i, DIB_RGB_COLORS); slow(m, r, h); runs(n ? "SetDIBitsToDevice, bottom first" : "SetDIBitsToDevice, top first", r, h, x);
            PatBlt(m, 0, 0, w, h, WHITENESS); x = StretchDIBits(m, 0, 0, w, h, 0, 0, w, h, p, &i, DIB_RGB_COLORS, SRCCOPY); slow(m, r, h); runs(n ? "StretchDIBits, bottom first" : "StretchDIBits, top first", r, h, x);
        }
        SelectObject(m, was); DeleteObject(b); free(p);
    }
    fprintf(o, "%d wrong\n", bad); fclose(o); return bad;
}
