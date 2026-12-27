/*
 * gidtest.c - RetroExtender probe: glyph numbers of bitmap and TrueType fonts
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * GIDTEST output-file
 *
 * With REXSHIM.DLL of the probe's folder.  For fonts of each kind: the glyph
 * numbers of some characters (GetGlyphIndicesW, with and without marking),
 * the width by number (GetCharWidth32A as cairo asks for it, bitmap fonts
 * only), and a text drawn by number against the same drawn by character.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static HMODULE sh; static FILE *out; static int bad;
static FARPROC F(const char *n) { FARPROC f = GetProcAddress(sh, n); if (!f) { fprintf(out, "not there: %s\n", n); bad++; } return f; }
static void ok(const char *t, int r) { fprintf(out, "%-60s %s\n", t, r ? "right" : "WRONG"); if (!r) bad++; fflush(out); }
int main(int c, char **v)
{
    static const char *const faces[] = { "MS Sans Serif", "System", "Fixedsys", "Courier", "Terminal", "Arial", "Roman" };
    static const WCHAR ch[] = { 'A', ' ', '.', 0x00E9, 0x2019, 0x2026, 0x011F, 0x0416, 0x4E00, 0xFFFE };
    static const WCHAR txt[] = { 'P', 'r', 'e', 'f', ' ', 0x00E9, 0x00FC, '.', 'x' };
    DWORD (WINAPI *gi)(HDC, LPCWSTR, int, LPWORD, DWORD); BOOL (WINAPI *cw)(HDC, UINT, UINT, LPINT); BOOL (WINAPI *et)(HDC, int, int, UINT, const RECT *, LPCWSTR, UINT, const INT *);
    int i, k; HDC dc; HBITMAP bm; BYTE a[2][32 * 25]; char line[120];
    if (c < 2 || (out = fopen(v[1], "w")) == NULL) return 1;
    sh = LoadLibraryA("REXSHIM.DLL");
    if (!sh) { fprintf(out, "no REXSHIM.DLL\n"); return 1; }
    *(FARPROC *)&gi = F("GetGlyphIndicesW"); *(FARPROC *)&cw = F("GetCharWidth32A"); *(FARPROC *)&et = F("ExtTextOutW");
    if (bad) return 1;
    dc = CreateCompatibleDC(NULL); bm = CreateBitmap(256, 25, 1, 1, NULL); SelectObject(dc, bm);
    for (i = 0; i < (int)(sizeof faces / sizeof faces[0]); i++) {
        HFONT f = CreateFontA(-13, 0, 0, 0, 400, 0, 0, 0, i == 4 ? OEM_CHARSET : ANSI_CHARSET, 0, 0, 0, 0, faces[i]); TEXTMETRICA tm; char real[64]; int bmp, fail = 0, big = 0; WORD g[10], m[10], t[16]; int w;
        SelectObject(dc, f); GetTextFaceA(dc, sizeof real, real); GetTextMetricsA(dc, &tm); bmp = !(tm.tmPitchAndFamily & TMPF_TRUETYPE);
        fprintf(out, "%s -> %s, %s, charset %u, characters %u-%u, default %u\n", faces[i], real, bmp ? "bitmap or vector" : "TrueType", tm.tmCharSet, tm.tmFirstChar, tm.tmLastChar, tm.tmDefaultChar);
        memset(g, 0xEE, sizeof g); memset(m, 0xEE, sizeof m);
        gi(dc, ch, 10, g, 0); gi(dc, ch, 10, m, 1);
        for (k = 0; k < 10; k++) {
            w = -1; if (bmp && m[k] != 0xFFFF && !cw(dc, m[k], m[k], &w)) fail++;
            if (bmp && m[k] != 0xFFFF && m[k] > 0xFF) big++;
            fprintf(out, "   U+%04X: %04x, marked %04x, width %d\n", ch[k], g[k], m[k], w);
        }
        sprintf(line, "%s: every number there has a width", real); if (bmp) ok(line, !fail && !big);
        sprintf(line, "%s: letters there, U+4E00 and U+FFFE not", real); ok(line, m[0] != 0xFFFF && m[1] != 0xFFFF && m[2] != 0xFFFF && m[8] == 0xFFFF && m[9] == 0xFFFF);
        gi(dc, txt, 9, t, 0);
        for (k = 0; k < 2; k++) { RECT r; SetRect(&r, 0, 0, 256, 25); memset(a[k], 0, sizeof a[k]); et(dc, 2, 2, ETO_OPAQUE | (k ? 0x10 : 0), &r, k ? (LPCWSTR)t : txt, 9, NULL); GetBitmapBits(bm, sizeof a[k], a[k]); }
        sprintf(line, "%s: drawn by number as by character", real); ok(line, !memcmp(a[0], a[1], sizeof a[0]));
        SelectObject(dc, GetStockObject(SYSTEM_FONT)); DeleteObject(f);
    }
    fprintf(out, "%d wrong\n", bad); fclose(out);
    return bad;
}
