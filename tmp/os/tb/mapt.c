#include <windows.h>
#include <stdio.h>
static const BYTE L[6] = { 0, 51, 102, 153, 204, 255 };
int main(void)
{
    struct { BITMAPINFOHEADER h; RGBQUAD q[256]; } b; BYTE px[256]; HBITMAP m; HDC s = GetDC(NULL), d = CreateCompatibleDC(s); int i; FILE *o = fopen("MAPT.TXT", "w"); HGDIOBJ ob;
    memset(&b, 0, sizeof b); b.h.biSize = 40; b.h.biWidth = 216; b.h.biHeight = 1; b.h.biPlanes = 1; b.h.biBitCount = 8;
    for (i = 0; i < 216; i++) { b.q[i].rgbRed = L[i / 36]; b.q[i].rgbGreen = L[i / 6 % 6]; b.q[i].rgbBlue = L[i % 6]; px[i] = (BYTE)i; }
    m = CreateDIBitmap(s, &b.h, CBM_INIT, px, (BITMAPINFO *)&b, DIB_RGB_COLORS); ob = SelectObject(d, m);
    for (i = 0; i < 216; i++) { COLORREF c = GetPixel(d, i, 0), n = GetNearestColor(s, RGB(b.q[i].rgbRed, b.q[i].rgbGreen, b.q[i].rgbBlue));
        fprintf(o, "%02x%02x%02x %02x%02x%02x %02x%02x%02x\n", b.q[i].rgbRed, b.q[i].rgbGreen, b.q[i].rgbBlue, GetRValue(c), GetGValue(c), GetBValue(c), GetRValue(n), GetGValue(n), GetBValue(n)); }
    SelectObject(d, ob); fclose(o); return 0;
}
