/*
 * dibzero.c - CreateDIBSection: is the memory of a new DIB section cleared?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT gives zeroed pages.  Programs rely on it (cairo marks a new surface as
 * "clear" and draws a small picture with an alpha channel straight into it).
 * DIBZERO FILE writes what it finds: for each size the number of sections that were
 * not clear when they were new, among 200 that were filled and deleted before.
 */
#include <windows.h>
#include <stdio.h>
int main(int c, char **v)
{
    static const int sz[] = { 8, 12, 16, 20, 24, 32, 48, 64, 128, 256 }; int i, n, k, bad = 0; FILE *o = c > 1 ? fopen(v[1], "w") : stdout;
    if (!o) return 2;
    for (i = 0; i < 10; i++) {
        int dirty = 0, words = 0, none = 0; HBITMAP keep[8] = { 0 };
        for (n = 0; n < 200; n++) {
            BITMAPINFO bi = { 0 }; void *p = NULL; HBITMAP b; DWORD *d; int t = 0;
            bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = sz[i]; bi.bmiHeader.biHeight = -sz[i]; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
            b = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &p, NULL, 0); if (!b || !p) { none++; continue; }
            d = (DWORD *)p; for (k = 0; k < sz[i] * sz[i]; k++) if (d[k]) t++;
            if (t) { dirty++; words += t; }
            for (k = 0; k < sz[i] * sz[i]; k++) d[k] = 0x80FF40C0;
            if (keep[n & 7]) DeleteObject(keep[n & 7]);
            keep[n & 7] = b;
        }
        for (n = 0; n < 8; n++) if (keep[n]) DeleteObject(keep[n]);
        fprintf(o, "%3dx%-3d %3d of 200 not clear (%d pixels), %d not made\n", sz[i], sz[i], dirty, words, none); bad += dirty != 0;
    }
    for (i = 0; i < 10; i++) {             /* (for comparison: bitmaps without bits given) */
        HDC dc = GetDC(NULL), m = CreateCompatibleDC(dc), g = CreateCompatibleDC(dc); int t[2] = { 0, 0 }, q; HBRUSH br = CreateSolidBrush(RGB(0xC0, 0x40, 0xFF)); RECT r;
        SetRect(&r, 0, 0, sz[i], sz[i]);
        for (q = 0; q < 2; q++) for (n = 0; n < 100; n++) {
            HBITMAP b = q ? CreateBitmap(sz[i], sz[i], GetDeviceCaps(dc, PLANES), GetDeviceCaps(dc, BITSPIXEL), NULL) : CreateCompatibleBitmap(dc, sz[i], sz[i]); HGDIOBJ ob = SelectObject(m, b); int d = 0;
            for (k = 0; k < sz[i] && !d; k++) if (GetPixel(m, k, k)) d = 1;
            t[q] += d; FillRect(m, &r, br); SelectObject(m, ob); DeleteObject(b);
        }
        DeleteObject(br); DeleteDC(m); DeleteDC(g); ReleaseDC(NULL, dc);
        fprintf(o, "%3dx%-3d CreateCompatibleBitmap %d of 100 not black, CreateBitmap %d of 100\n", sz[i], sz[i], t[0], t[1]);
    }
    fprintf(o, "%d wrong\n", bad); if (o != stdout) fclose(o); return bad != 0;
}
