/*
 * wgttest.c - RetroExtender probe: which face the font mapper takes for a weight
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   WGTTEST OUTPUT-FILE [FACE [HEIGHT]]
 *
 * For each weight from 100 to 900: the weight and the widths of what CreateFont gave, whether GDI makes it bold itself
 * (tmOverhang, the width of "mm" against twice "m"), and the width of one line of text.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv)
{
    static const char T[] = "Drive Properties"; FILE *out; HDC dc = GetDC(NULL); int q, w, h = argc > 3 ? atoi(argv[3]) : -19; const char *f = argc > 2 ? argv[2] : "Arial"; HFONT fn, o; TEXTMETRICA t; SIZE s, m, m2; char n[40];
    if (argc < 2 || (out = fopen(argv[1], "w")) == NULL) return 2;
    fprintf(out, "WGTTEST %08lx %s %d\n", GetVersion(), f, h);
    for (q = 0; q < 3; q++) for (w = 400; w <= 800; w += w == 550 || w == 600 ? 50 : 100) {
        static const BYTE Q[3] = { DEFAULT_QUALITY, DRAFT_QUALITY, PROOF_QUALITY }; HDC m3 = CreateCompatibleDC(dc); HBITMAP b = CreateBitmap(260, 40, 1, 1, NULL), ob; int x, y, last = 0, ink = 0;
        fn = CreateFontA(h, 0, 0, 0, w, 0, 0, 0, DEFAULT_CHARSET, 0, 0, Q[q], 0, f); ob = SelectObject(m3, b); o = SelectObject(m3, fn);
        PatBlt(m3, 0, 0, 260, 40, WHITENESS); TextOutA(m3, 2, 2, T, sizeof T - 1); GetTextMetricsA(m3, &t); GetTextFaceA(m3, sizeof n, n); GetTextExtentPointA(m3, T, sizeof T - 1, &s); GetTextExtentPointA(m3, "m", 1, &m); GetTextExtentPointA(m3, "mm", 2, &m2);
        for (x = 0; x < 260; x++) for (y = 0; y < 40; y++) if (!GetPixel(m3, x, y)) { last = x; ink++; }
        fprintf(out, "quality %d weight %3d: %s, weight %ld, average %ld, overhang %ld, m %ld mm %ld, text %ld x %ld, ink to %d, %d points\n", Q[q], w, n, t.tmWeight, t.tmAveCharWidth, t.tmOverhang, m.cx, m2.cx, s.cx, s.cy, last - 1, ink);
        SelectObject(m3, o); SelectObject(m3, ob); DeleteObject(fn); DeleteObject(b); DeleteDC(m3);
    }
    fprintf(out, "done\n"); fclose(out); ReleaseDC(NULL, dc);
    return 0;
}
