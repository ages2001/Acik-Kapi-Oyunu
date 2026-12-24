#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef int (WINAPI *GSD)(HDC, HBITMAP, UINT, UINT, void *, BITMAPINFO *, UINT);
int main(void)
{
    HMODULE sh = LoadLibraryA("C:\\REXAPPS\\REX\\REXSHIM.DLL"); GSD g1 = (GSD)GetProcAddress(sh, "GetDIBits"), s1 = (GSD)GetProcAddress(sh, "SetDIBits"), g0 = (GSD)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "GetDIBits");
    static BITMAPINFO bi; static DWORD q[40 * 6], r[40 * 6], p[40 * 6]; static BYTE raw[200]; HDC s = GetDC(NULL); HBITMAP b = CreateCompatibleBitmap(s, 40, 6); int i, k, w; BITMAP bm; LONG n;
    GetObjectA(b, sizeof bm, &bm); printf("%d x %d, %d bytes a row, %d planes %d bits\n", bm.bmWidth, bm.bmHeight, bm.bmWidthBytes, bm.bmPlanes, bm.bmBitsPixel);
    bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 40; bi.bmiHeader.biHeight = -6; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    for (i = 0; i < 240; i++) p[i] = ((DWORD)(i * 37 & 255) << 16) | ((DWORD)(i * 91 & 255) << 8) | (i * 13 & 255);
    s1(s, b, 0, 6, p, &bi, 0);
    w = g0(s, b, 0, 6, q, &bi, 0); printf("GDI %d\n", w); w = g1(s, b, 0, 6, r, &bi, 0); printf("REX %d\n", w);
    n = GetBitmapBits(b, sizeof raw, raw); printf("raw %ld:", n); for (i = 0; i < 20; i++) printf(" %02X", raw[i]); printf("\n");
    for (k = 0; k < 6; k += 1) { printf("GDI "); for (i = 0; i < 10; i++) printf(" %06lX", q[k * 40 + i]); printf("\nREX "); for (i = 0; i < 10; i++) printf(" %06lX", r[k * 40 + i]); printf("\n"); }
    return 0;
}
