/* dibspd.c - DIBSPD [N] : milliseconds for what the setup of Office 2007 draws again and again: a 32-bit DIB section of 620 x 90 to the screen */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int c, char **v)
{
    int n = c > 1 ? atoi(v[1]) : 50, i, k; HDC s = GetDC(NULL), m = CreateCompatibleDC(s), h = CreateCompatibleDC(s); BITMAPINFO bi; DWORD *p, *q, t; HBITMAP b, a; HMODULE im = LoadLibraryA("MSIMG32.DLL");
    BOOL (WINAPI *ab)(HDC, int, int, int, int, HDC, int, int, int, int, BLENDFUNCTION) = (BOOL (WINAPI *)(HDC, int, int, int, int, HDC, int, int, int, int, BLENDFUNCTION))GetProcAddress(im, "AlphaBlend"); BLENDFUNCTION bf = { 0, 0, 255, 1 };
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 620; bi.bmiHeader.biHeight = -90; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    b = CreateDIBSection(m, &bi, 0, (void **)&p, NULL, 0); bi.bmiHeader.biWidth = 240; bi.bmiHeader.biHeight = -40; a = CreateDIBSection(m, &bi, 0, (void **)&q, NULL, 0);
    if (!b || !a) { printf("no DIB section, error %lu\n", GetLastError()); return 1; }
    for (i = 0; i < 620 * 90; i++) p[i] = 0x00C0C0C0; for (i = 0; i < 240 * 40; i++) { k = (i % 240) * 255 / 240; q[i] = (DWORD)k << 24 | (DWORD)k << 16 | (DWORD)k << 8 | (DWORD)k; }
    SelectObject(m, b); SelectObject(h, a);
    t = GetTickCount(); for (i = 0; i < n; i++) BitBlt(s, 5, 5, 620, 90, m, 0, 0, SRCCOPY); printf("%d x to the screen, nothing changed: %lu ms\n", n, GetTickCount() - t);
    t = GetTickCount(); for (i = 0; i < n; i++) { p[620 * 40 + i] ^= 0x00FF00FF; BitBlt(s, 5, 5, 620, 90, m, 0, 0, SRCCOPY); } printf("%d x to the screen, one row changed: %lu ms\n", n, GetTickCount() - t);
    t = GetTickCount(); for (i = 0; i < n; i++) { SetTextColor(m, i); SetBkMode(m, TRANSPARENT); MoveToEx(m, 5, i % 90, NULL); LineTo(m, 50, i % 90); } printf("%d x a line drawn into it: %lu ms\n", n, GetTickCount() - t);
    if (ab) { t = GetTickCount(); for (i = 0; i < n; i++) { PatBlt(m, 0, 0, 620, 90, WHITENESS); ab(m, i * 4 % 380, 50, 240, 40, h, 0, 0, 240, 40, bf); BitBlt(s, 5, 5, 620, 90, m, 0, 0, SRCCOPY); } printf("%d x cleared, a highlight blended, to the screen: %lu ms\n", n, GetTickCount() - t); }
    return 0;
}
