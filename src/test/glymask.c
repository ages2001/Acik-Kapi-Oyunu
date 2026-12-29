/*
 * glymask.c - letters as masks, the way Cairo makes them for text on a transparent ground
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * GLYMASK OUT.TXT: for several fonts the glyph numbers of "Ab" (GetGlyphIndicesW), the box
 * of each (GetGlyphOutlineW, GGO_METRICS | GGO_GLYPH_INDEX), the letter drawn black on a
 * white 32-bit section after SaveDC / SetGraphicsMode / SetWorldTransform (ExtTextOutW,
 * ETO_GLYPH_INDEX), and how many dark pixels there are.  Pale Moon's About box had no text
 * on Windows 95 and 98.
 */
#include <windows.h>
#include <stdio.h>
#ifndef GGO_GLYPH_INDEX
#define GGO_GLYPH_INDEX 0x80
#endif
#ifndef ETO_GLYPH_INDEX
#define ETO_GLYPH_INDEX 0x10
#endif
typedef DWORD (WINAPI *P_GGI)(HDC, LPCWSTR, int, LPWORD, DWORD); typedef BOOL (WINAPI *P_SWT)(HDC, const XFORM *); typedef int (WINAPI *P_SGM)(HDC, int);
static FILE *o; static int bad; static P_GGI ggi; static P_SWT swt; static P_SGM sgm;
static int draw(HFONT f, WORD g, int w, int h, int x, int y, int how, float sc)
{
    BITMAPINFO bi; DWORD *p = NULL; HDC s = GetDC(NULL), dc = CreateCompatibleDC(s); HBITMAP b; HGDIOBJ ob, of; RECT r; int i, n = 0, sv; XFORM xf; BOOL t; WCHAR gi = g; int gm = 0; BOOL wt = TRUE; int zero = 0;
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&p, NULL, 0); ob = SelectObject(dc, b); SetRect(&r, 0, 0, w, h); FillRect(dc, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
    sv = SaveDC(dc);
    if (how) { gm = sgm(dc, GM_ADVANCED); }
    of = SelectObject(dc, f);
    if (how) { xf.eM11 = xf.eM22 = sc; xf.eM12 = xf.eM21 = xf.eDx = xf.eDy = 0; wt = swt(dc, &xf); SetMapMode(dc, MM_TEXT); x = (int)(x / sc); y = (int)(y / sc); }
    SetTextColor(dc, RGB(0, 0, 0)); SetTextAlign(dc, TA_BASELINE | TA_LEFT); SetBkMode(dc, TRANSPARENT);
    t = ExtTextOutW(dc, x, y, ETO_GLYPH_INDEX, NULL, &gi, 1, how == 2 ? &zero : NULL);
    if (how) { xf.eM11 = xf.eM22 = 1; swt(dc, &xf); SetGraphicsMode(dc, GM_COMPATIBLE); }
    SelectObject(dc, of); RestoreDC(dc, sv); GdiFlush();
    for (i = 0; i < w * h; i++) if ((p[i] & 0xFF) < 128) n++;
    if (!t || (how && (!gm || !wt))) fprintf(o, "      (text %d, SaveDC %d, SetGraphicsMode %d, SetWorldTransform %d)\n", t, sv, gm, wt);
    SelectObject(dc, ob); DeleteObject(b); DeleteDC(dc); ReleaseDC(NULL, s); return n;
}
int main(int c, char **v)
{
    static const struct { const char *n; int h, w; } F[] = { { "Arial", -14, 400 }, { "Arial", -14, 700 }, { "Arial", -26, 400 }, { "Courier New", -14, 400 }, { "Times New Roman", -16, 400 }, { "MS Sans Serif", -13, 400 }, { "Arial", -448, 400 } };
    int i, k; HMODULE gd = GetModuleHandleA("GDI32.DLL");
    o = c > 1 ? fopen(v[1], "w") : stdout; if (!o) return 2;
    ggi = (P_GGI)GetProcAddress(gd, "GetGlyphIndicesW"); swt = (P_SWT)GetProcAddress(gd, "SetWorldTransform"); sgm = (P_SGM)GetProcAddress(gd, "SetGraphicsMode"); if (!ggi || !swt || !sgm) { fprintf(o, "functions missing\n"); fclose(o); return 3; }
    for (i = 0; i < 7; i++) {
        HDC dc = CreateCompatibleDC(NULL); LOGFONTW lf; HFONT f; HGDIOBJ of; WORD g[2] = { 0, 0 }; MAT2 m = { { 0, 1 }, { 0, 0 }, { 0, 0 }, { 0, 1 } }; float sc = F[i].h < -100 ? 1.0f / 32 : 1.0f;
        memset(&lf, 0, sizeof lf); lf.lfHeight = F[i].h; lf.lfWeight = F[i].w; for (k = 0; F[i].n[k]; k++) lf.lfFaceName[k] = (WCHAR)F[i].n[k];
        f = CreateFontIndirectW(&lf); of = SelectObject(dc, f); k = (int)ggi(dc, L"Ab", 2, g, 0); fprintf(o, "%s %d %d: indices %d: %u %u\n", F[i].n, F[i].h, F[i].w, k, g[0], g[1]);
        for (k = 0; k < 2; k++) {
            GLYPHMETRICS gm; DWORD r, e; int n0, n1, n2, w, h; memset(&gm, 0xEE, sizeof gm); SetLastError(0); r = GetGlyphOutlineW(dc, g[k], GGO_METRICS | GGO_GLYPH_INDEX, &gm, 0, NULL, &m); e = GetLastError();
            w = (int)(gm.gmBlackBoxX * sc) + 2; h = (int)(gm.gmBlackBoxY * sc) + 2;
            fprintf(o, "  %c: box answer %ld error %lu, %u x %u at %ld,%ld advance %d\n", "Ab"[k], (long)r, r == GDI_ERROR ? e : 0, gm.gmBlackBoxX, gm.gmBlackBoxY, gm.gmptGlyphOrigin.x, gm.gmptGlyphOrigin.y, gm.gmCellIncX);
            if (r == GDI_ERROR || w < 3 || h < 3 || w > 500 || h > 500) { bad += F[i].n[0] != 'M'; w = h = 40; gm.gmptGlyphOrigin.x = 0; gm.gmptGlyphOrigin.y = (LONG)(30 / sc); }
            n0 = sc == 1.0f ? draw(f, g[k], w, h, -gm.gmptGlyphOrigin.x + 1, gm.gmptGlyphOrigin.y + 1, 0, sc) : -1; n1 = draw(f, g[k], w, h, (int)(-gm.gmptGlyphOrigin.x * sc) + 1, (int)(gm.gmptGlyphOrigin.y * sc) + 1, 1, sc); n2 = draw(f, g[k], w, h, (int)(-gm.gmptGlyphOrigin.x * sc) + 1, (int)(gm.gmptGlyphOrigin.y * sc) + 1, 2, sc);
            fprintf(o, "     dark pixels: plain %d, with a transform %d, with distances %d\n", n0, n1, n2); if (n1 < 5 || n2 < 5) bad++;
        }
        SelectObject(dc, of); DeleteObject(f); DeleteDC(dc);
    }
    fprintf(o, "%d wrong\n", bad); if (o != stdout) fclose(o); return bad != 0;
}
