/* blitlate.c - RetroExtender probe: is a copy into a DIB section there when the call returns?   BLITLATE OUT
 * by the Retro Driver Consortium (initial development: ages2001)
 * Windows NT 3.x keeps drawing calls together and does them later; NT 4.0 and later do BitBlt at once, and programs rely on it (cairo in Firefox 10:
 * copy a piece in, draw a picture over it in memory, copy it back - the first copy came last, no picture was seen).  "late 0" is right.
 */
#include <windows.h>
#include <stdio.h>
int main(int c, char **v)
{
    HDC s = GetDC(NULL), a = CreateCompatibleDC(s), b = CreateCompatibleDC(s); BITMAPINFO bi; DWORD *p; HBITMAP d, m; int i, k, late[6] = { 0 }; FILE *f = c > 1 ? fopen(v[1], "w") : stdout; volatile DWORD *q; HBRUSH br[2];
    static const char *const N[6] = { "BitBlt", "StretchBlt", "PatBlt", "FillRect", "StretchDIBits", "BitBlt, then GdiFlush" }; RECT r; DWORD px = 0x00336699;
    HBITMAP (WINAPI *cs)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD) = (void *)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "CreateDIBSection"); if (!cs) { fprintf(f, "no CreateDIBSection\n"); return 1; }
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 32; bi.bmiHeader.biHeight = -32; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    d = cs(s, &bi, DIB_RGB_COLORS, (void **)&p, NULL, 0); m = CreateCompatibleBitmap(s, 32, 32); SelectObject(a, d); SelectObject(b, m); SetRect(&r, 0, 0, 32, 32); q = p; br[0] = CreateSolidBrush(RGB(255, 255, 255)); br[1] = CreateSolidBrush(RGB(255, 0, 0));
    PatBlt(b, 0, 0, 32, 32, WHITENESS); GdiFlush();
    for (k = 0; k < 6; k++) for (i = 0; i < 100; i++) {
        memset(p, 0, 32 * 32 * 4);
        switch (k) { case 0: case 5: BitBlt(a, 0, 0, 32, 32, b, 0, 0, SRCCOPY); if (k == 5) GdiFlush(); break; case 1: StretchBlt(a, 0, 0, 32, 32, b, 0, 0, 16, 16, SRCCOPY); break; case 2: PatBlt(a, 0, 0, 32, 32, WHITENESS); break; case 3: FillRect(a, &r, br[i & 1]); break;
        case 4: bi.bmiHeader.biWidth = 1; bi.bmiHeader.biHeight = 1; StretchDIBits(a, 0, 0, 32, 32, 0, 0, 1, 1, &px, &bi, DIB_RGB_COLORS, SRCCOPY); break; }
        if (!(q[16 * 32 + 16] & 0xFFFFFF)) late[k]++;
        GdiFlush();
    }
    fprintf(f, "Windows %d.%d, %d bits\n", LOBYTE(GetVersion()), HIBYTE(LOWORD(GetVersion())), GetDeviceCaps(s, BITSPIXEL)); for (k = 0; k < 6; k++) fprintf(f, "%-24s late %d of 100\n", N[k], late[k]); fprintf(f, "end\n"); fclose(f); return 0;
}
