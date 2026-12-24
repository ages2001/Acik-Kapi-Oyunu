#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef int (WINAPI *GSD)(HDC, HBITMAP, UINT, UINT, void *, BITMAPINFO *, UINT);
static int rows(const char *who, const DWORD *q, const DWORD *want, int w, int h)
{   /* where does each row come from? */
    int i, j, k, last = -9999, n = 0; printf("  %s:", who);
    for (i = 0; i < h; i++) {
        int best = -1, bn = 0;
        for (j = 0; j < h; j++) { int c = 0; for (k = 0; k < w; k++) c += ((q[i * w + k] ^ want[j * w + k]) & 0xFFFFFF) == 0; if (c > bn) { bn = c; best = j; } }
        if (bn < w * 3 / 4) best = -1;
        if (best == -1 ? last != -1 : best != last + 1) { if (n++ < 12) printf(" row %d is %d", i, best); }
        last = best;
    }
    printf(" (%d breaks)\n", n); return 0;
}
int main(void)
{
    static const int ws[] = { 100, 200, 200, 400, 400, 640 }, hs[] = { 80, 90, 160, 100, 300, 200 };
    static BITMAPINFO bi; HMODULE sh = LoadLibraryA("C:\\REXAPPS\\REX\\REXSHIM.DLL"); GSD g1 = (GSD)GetProcAddress(sh, "GetDIBits"); HDC s = GetDC(NULL), m = CreateCompatibleDC(s); int i, t, k;
    for (t = 0; t < 6; t++) for (k = 0; k < 2; k++) {
        int w = ws[t], h = hs[t]; HBITMAP b = CreateCompatibleBitmap(s, w, h); DWORD seed = 1, *q = (DWORD *)malloc(w * h * 4), *want = (DWORD *)malloc(w * h * 4); HGDIOBJ o = SelectObject(m, b); int a[640], wi = k ? h : -h;
        /* each row its own pattern, drawn with GDI: 16 vertical bars shifted by the row */
        for (i = 0; i < h; i++) { int x; for (x = 0; x < w; x += 8) { static const COLORREF c[4] = { 0, 0xFFFFFF, 0xFF, 0xFF00 }; HBRUSH br; RECT r; int z; seed = seed * 1103515245UL + 12345UL; z = (int)(seed >> 16) & 3; br = CreateSolidBrush(c[z]); SetRect(&r, x, i, x + 8 > w ? w : x + 8, i + 1); FillRect(m, &r, br); DeleteObject(br); { int y; for (y = r.left; y < r.right; y++) want[i * w + y] = z == 0 ? 0 : z == 1 ? 0xFFFFFF : z == 2 ? 0xFF0000 : 0xFF00; } } }
        SelectObject(m, o); GdiFlush(); (void)a;
        memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = wi; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        printf("%d x %d, height %d\n", w, h, wi);
        memset(q, 0x77, w * h * 4); GetDIBits(s, b, 0, h, q, &bi, 0); rows("GDI", q, want, w, h);
        memset(q, 0x77, w * h * 4); g1(s, b, 0, h, q, &bi, 0); rows("REX", q, want, w, h);
        DeleteObject(b); free(q); free(want);
    }
    return 0;
}
