/* mftest.c - scratch probe: which font a face + charset gives, and the shape of one character (office worker) */
#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv)
{
    FILE *o = fopen(argv[1], "w"); HDC dc; int i, x, y, r = 0; static const int cs[] = { 1, 2, 0 }; const char *face = argc > 2 ? argv[2] : "Marlett"; int ch = argc > 4 ? atoi(argv[4]) : '6';
    if (!o) return 1;
    if (argc > 3 && argv[3][0] != '-') { r = AddFontResourceA(argv[3]); fprintf(o, "AddFontResource %d err %lu\n", r, r ? 0 : GetLastError()); }
    dc = CreateCompatibleDC(NULL);
    for (i = 0; i < 3; i++) {
        HBITMAP bm = CreateBitmap(40, 24, 1, 1, NULL), ob; HFONT f = CreateFontA(-16, 0, 0, 0, FW_NORMAL, 0, 0, 0, cs[i], 0, 0, 0, 0, face), of; TEXTMETRICA tm; char g[64], c[2]; RECT rc;
        ob = (HBITMAP)SelectObject(dc, bm); of = (HFONT)SelectObject(dc, f); g[0] = 0; GetTextFaceA(dc, 64, g); GetTextMetricsA(dc, &tm);
        fprintf(o, "charset %d: face \"%s\" tm charset %d first %d last %d pitch %x height %ld\n", cs[i], g, tm.tmCharSet, tm.tmFirstChar, tm.tmLastChar, tm.tmPitchAndFamily, tm.tmHeight);
        SetRect(&rc, 0, 0, 40, 24); FillRect(dc, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH)); c[0] = (char)ch; c[1] = 0; TextOutA(dc, 2, 2, c, 1);
        for (y = 0; y < 24; y++) { for (x = 0; x < 24; x++) fputc(GetPixel(dc, x, y) ? '.' : '#', o); fputc('\n', o); }
        SelectObject(dc, of); SelectObject(dc, ob); DeleteObject(f); DeleteObject(bm);
    }
    if (r) RemoveFontResourceA(argv[3]);
    fclose(o); return 0;
}
