#include <windows.h>
#include <stdio.h>
int main(void)
{
    struct { BITMAPINFOHEADER h; DWORD q[256]; } b; HDC s = GetDC(NULL), m = CreateCompatibleDC(NULL); int k, i, r; HBITMAP t; FILE *o = fopen("C:\\DCT.TXT", "w");
    for (k = 0; k < 4; k++) {
        static const int bp[4] = { 1, 4, 8, 4 };
        memset(&b, 0, sizeof b); b.h.biSize = 40; b.h.biWidth = 16; b.h.biHeight = 16; b.h.biPlanes = 1; b.h.biBitCount = (WORD)bp[k];
        t = k == 3 ? CreateCompatibleBitmap(s, 1, 1) : CreateBitmap(1, 1, 1, bp[k], NULL);
        SetLastError(0); r = GetDIBits(k & 1 ? s : m, t, 0, 0, NULL, (BITMAPINFO *)&b, DIB_RGB_COLORS);
        fprintf(o, "%s %d: bitmap %lx answer %d error %lu, bits %d used %lu:", k == 3 ? "compatible" : "CreateBitmap", bp[k], (DWORD)t, r, GetLastError(), b.h.biBitCount, b.h.biClrUsed);
        for (i = 0; i < 16; i++) fprintf(o, " %06lx", b.q[i]); fprintf(o, " .. %06lx\n", b.q[255]);
    }
    fclose(o); return 0;
}
