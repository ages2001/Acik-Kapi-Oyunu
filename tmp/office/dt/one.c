#include <windows.h>
#include <stdio.h>
typedef HBITMAP (WINAPI *CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD); typedef HGDIOBJ (WINAPI *SEL)(HDC, HGDIOBJ); typedef BOOL (WINAPI *AB)(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
int main(void)
{
    HMODULE m = LoadLibraryA("REXSHIM.DLL"); CDS cds = (CDS)GetProcAddress(m, "CreateDIBSection"); SEL sel = (SEL)GetProcAddress(m, "SelectObject"); AB ab = (AB)GetProcAddress(m, "AlphaBlend"); AB ab2 = (AB)GetProcAddress(m, "GdiAlphaBlend");
    BITMAPINFO b = {{sizeof b.bmiHeader, 10, 10, 1, 32}}; DWORD *p, *q; HDC s = GetDC(0), d1 = CreateCompatibleDC(s), d2 = CreateCompatibleDC(s); HBITMAP b1 = cds(s, &b, 0, (void **)&p, 0, 0), b2 = cds(s, &b, 0, (void **)&q, 0, 0); int i, r; RECT c;
    sel(d1, b1); sel(d2, b2); for (i = 0; i < 100; i++) { p[i] = 0x00102030; q[i] = 0xffa6a00c; }
    printf("clip %d", GetClipBox(d1, &c)); printf(" %ld %ld %ld %ld, map %d\n", c.left, c.top, c.right, c.bottom, GetMapMode(d1));
    r = ab(d1, 2, 3, 4, 5, d2, 1, 1, 4, 5, 0x011a0000); GdiFlush(); printf("AlphaBlend %d: %08lx outside %08lx\n", r, p[(9 - 4) * 10 + 3], p[0]);
    r = ab2(d1, 2, 3, 4, 5, d2, 1, 1, 4, 5, 0x01ff0000); GdiFlush(); printf("GdiAlphaBlend %d: %08lx outside %08lx\n", r, p[(9 - 4) * 10 + 3], p[0]);
    return 0;
}
