#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int c, char **v)
{
    HMODULE sh = c > 1 ? LoadLibraryA(v[1]) : NULL; BITMAPINFO bi; void *bits; HDC s = GetDC(NULL), m = CreateCompatibleDC(s); HBITMAP b; int k;
    COLORREF (WINAPI *gp)(HDC, int, int) = (void *)GetProcAddress(sh ? sh : GetModuleHandleA("GDI32.DLL"), "GetPixel"), (WINAPI *sp)(HDC, int, int, COLORREF) = (void *)GetProcAddress(sh ? sh : GetModuleHandleA("GDI32.DLL"), "SetPixel");
    HBITMAP (WINAPI *cds)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD) = (void *)GetProcAddress(sh ? sh : GetModuleHandleA("GDI32.DLL"), "CreateDIBSection"); HGDIOBJ (WINAPI *sel)(HDC, HGDIOBJ) = (void *)GetProcAddress(sh ? sh : GetModuleHandleA("GDI32.DLL"), "SelectObject"); int (WINAPI *icr)(HDC, int, int, int, int) = (void *)GetProcAddress(sh ? sh : GetModuleHandleA("GDI32.DLL"), "IntersectClipRect");
    for (k = 32; k >= 16; k -= 8) {
        memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 20; bi.bmiHeader.biHeight = 20; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = (WORD)k;
        b = cds(s, &bi, 0, &bits, NULL, 0); sel(m, b); memset(bits, 0x55, 20 * 20 * k / 8);
        printf("%d bits: %06lX, outside %08lX, set %08lX, read %08lX, ", k, gp(m, 5, 5), gp(m, 25, 5), sp(m, 6, 6, 0xC86432), gp(m, 6, 6));
        icr(m, 0, 0, 10, 10); printf("clipped: read inside %08lX outside %08lX, set outside %08lX\n", gp(m, 5, 5), gp(m, 15, 15), sp(m, 15, 15, 0xFF)); SelectClipRgn(m, NULL);
    }
    return 0;
}
