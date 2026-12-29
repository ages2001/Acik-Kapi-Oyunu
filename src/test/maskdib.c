/* maskdib.c - GetDIBits of a bitmap of one bit (black, white, black, white ...) and of one like the screen (black, red, grey, white)
 * into every depth: the lines, the first eight points, the colours they stand for.  MASKDIB OUT.TXT; by the Retro Driver Consortium
 * (initial development: ages2001) */
#include <windows.h>
#include <stdio.h>
int main(int ac, char **av)
{
    static const int bpp[] = { 1, 4, 8, 16, 24, 32 }; static BYTE bits[32 * 32 * 4]; struct { BITMAPINFOHEADER h; RGBQUAD c[256]; } bi; FILE *o = fopen(ac > 1 ? av[1] : "C:\\MASKDIB.TXT", "w");
    HDC dc = GetDC(NULL), m = CreateCompatibleDC(dc); int k, i, x, r, bad = 0; HBITMAP b[2]; static const COLORREF c1[4] = { 0, 0xFFFFFF, 0, 0xFFFFFF }, c2[4] = { 0, 0x0000FF, 0x808080, 0xFFFFFF };
    if (!o) return 99;
    b[0] = CreateBitmap(16, 16, 1, 1, NULL); b[1] = CreateCompatibleBitmap(dc, 16, 16);
    for (k = 0; k < 2; k++) { HGDIOBJ old = SelectObject(m, b[k]); for (x = 0; x < 16; x++) for (i = 0; i < 16; i++) SetPixel(m, x, i, (k ? c2 : c1)[x & 3]); SelectObject(m, old); }
    for (k = 0; k < 2; k++) for (i = 0; i < 6; i++) {
        int no = 0; memset(&bi, 0, sizeof bi); memset(bits, 0xEE, sizeof bits); bi.h.biSize = sizeof bi.h; bi.h.biWidth = 16; bi.h.biHeight = 16; bi.h.biPlanes = 1; bi.h.biBitCount = (WORD)bpp[i];
        r = GetDIBits(dc, b[k], 0, 16, bits, (BITMAPINFO *)&bi, DIB_RGB_COLORS); fprintf(o, "%s to %2d bits: %2d lines, used %lu:", k ? "like the screen" : "one bit        ", bpp[i], r, bi.h.biClrUsed);
        for (x = 0; x < 4; x++) {
            DWORD v = 0, c; RGBQUAD q;
            switch (bpp[i]) { case 1: v = bits[0] >> (7 - x) & 1; break; case 4: v = bits[x / 2] >> (x & 1 ? 0 : 4) & 15; break; case 8: v = bits[x]; break; case 16: v = ((WORD *)bits)[x]; break; case 24: v = bits[x * 3] | bits[x * 3 + 1] << 8 | bits[x * 3 + 2] << 16; break; case 32: v = ((DWORD *)bits)[x]; }
            if (bpp[i] <= 8) { q = bi.c[v]; c = RGB(q.rgbRed, q.rgbGreen, q.rgbBlue); } else if (bpp[i] == 16) c = RGB((v >> 10 & 31) * 255 / 31, (v >> 5 & 31) * 255 / 31, (v & 31) * 255 / 31); else c = RGB(v >> 16 & 255, v >> 8 & 255, v & 255);
            if (bpp[i] > 1 && c != (k ? c2 : c1)[x] && !(bpp[i] == 16 && x == 2)) no = 1;
            fprintf(o, " %lX=%06lX", v, c);
        }
        if (bpp[i] == 8 && (bits[3] != 255 || bits[0] != 0)) no = 1;          /* white is the last one, black the first */
        if (r != 16) no = 1;
        bad += no; fprintf(o, "%s\n", no ? "  WRONG" : "");
    }
    fprintf(o, "%d wrong\n", bad); fclose(o); return bad;
}
