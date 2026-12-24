#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef int (WINAPI *GSD)(HDC, HBITMAP, UINT, UINT, void *, BITMAPINFO *, UINT);
int main(void)
{
    static const int ws[] = { 40, 100, 200, 400, 400, 400, 400, 640, 640 }, hs[] = { 6, 80, 160, 100, 160, 170, 300, 200, 480 };
    HMODULE sh = LoadLibraryA("C:\\REXAPPS\\REX\\REXSHIM.DLL"); GSD g1 = (GSD)GetProcAddress(sh, "GetDIBits"), s1 = (GSD)GetProcAddress(sh, "SetDIBits"), g0 = (GSD)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "GetDIBits");
    static BITMAPINFO bi; DWORD *q, *r, *p; BYTE *raw; HDC s = GetDC(NULL); int i, k, t; LONG n;
    for (t = 0; t < 9; t++) {
        int w = ws[t], h = hs[t], bad = 0, first = -1, flip = 0, ret; HBITMAP b = CreateCompatibleBitmap(s, w, h); DWORD seed = 1;
        p = (DWORD *)malloc(w * h * 4); q = (DWORD *)malloc(w * h * 4); r = (DWORD *)malloc(w * h * 4); raw = (BYTE *)malloc(w * h);
        memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        for (i = 0; i < w * h; i++) { seed = seed * 1103515245UL + 12345UL; p[i] = (seed >> 7) & 0xFFFFFF; }
        s1(s, b, 0, h, p, &bi, 0);
        memset(q, 0x77, w * h * 4); memset(r, 0x77, w * h * 4);
        g0(s, b, 0, h, q, &bi, 0); ret = g1(s, b, 0, h, r, &bi, 0); n = GetBitmapBits(b, w * h, raw);
        for (i = 0; i < w * h; i++) if ((q[i] ^ r[i]) & 0xFFFFFF) { if (first < 0) first = i; bad++; }
        for (i = 0; i < h; i++) for (k = 0; k < w; k++) if (((q[i * w + k] ^ r[(h - 1 - i) * w + k]) & 0xFFFFFF) == 0) flip++;
        printf("%d x %d: REX %d rows, GetBitmapBits %ld, %d of %d differ, first at row %d column %d; upside down %d the same\n", w, h, ret, n, bad, w * h, first / w, first % w, flip);
        DeleteObject(b); free(p); free(q); free(r); free(raw);
    }
    return 0;
}
