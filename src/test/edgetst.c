/*
 * edgetst.c - DrawEdge and DrawFrameControl, every kind, as numbers to compare between systems
 * by the Retro Driver Consortium (initial development: ages2001) - GPL-2.0
 *
 *   EDGETST              result: EDGETST.TXT in the current folder
 *
 * Each call draws into a picture of 24 bits; the colours are written as the
 * system colour they are (letters below; pairs that are one colour on Windows NT 3.1 are one letter), so two systems with other colour
 * schemes give the same text.  DrawEdge: 16 edges with 256 combinations of
 * sides, diagonal, middle, soft, flat and mono.  Run it natively on Windows
 * XP (without a visual style), through REX on an old one, and compare.
 */
#include <windows.h>
#include <stdio.h>

#define W 14
#define H 12
static DWORD *g_bits; static HDC g_dc; static FILE *g_f; static COLORREF g_c[8]; static const int IX[8] = { 20, 22, 16, 21, 15, 5, 6, 0 };
/* 20 highlight h, 22 light l, 16 shadow s, 21 dark shadow d, 15 face f, 5 window w, 6 frame b; - = the ground */
/* (Windows NT 3.1 draws light in the face colour and dark in the frame colour: one letter for each pair) */
static const char LT[] = "hfsdfhd";
#define GROUND RGB(255, 0, 255)

static char letter(COLORREF c)
{
    int i;
    if (c == GROUND) return '-';
    for (i = 0; i < 7; i++) if (c == g_c[i]) return LT[i];
    return '?';
}
static void clear(void) { RECT r; HBRUSH b = CreateSolidBrush(GROUND); SetRect(&r, 0, 0, W, H); FillRect(g_dc, &r, b); DeleteObject(b); }
static DWORD crc(char *txt)
{
    DWORD c = 0xFFFFFFFFUL; int x, y, k; char *t = txt;
    GdiFlush();
    for (y = 0; y < H; y++) { for (x = 0; x < W; x++) { DWORD d = g_bits[y * W + x]; *t++ = letter(RGB((BYTE)(d >> 16), (BYTE)(d >> 8), (BYTE)d)); } *t++ = '\n'; }
    *t = 0;
    for (t = txt; *t; t++) { c ^= (BYTE)*t; for (k = 0; k < 8; k++) c = c & 1 ? (c >> 1) ^ 0xEDB88320UL : c >> 1; }
    return ~c;
}
int main(int argc, char **argv)
{
    BITMAPINFO bi; HBITMAP bm; int e, f, i; char txt[(W + 1) * H + 1]; RECT r; DWORD c; HDC s = GetDC(NULL);
    static const UINT ctl[][2] = { { 1, 0x1F }, { 2, 3 }, { 3, 0x1F }, { 4, 0x1F }, { 5, 0xFF } };
    int show = argc > 1 ? atoi(argv[1]) : -1;
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    g_dc = CreateCompatibleDC(s); bm = CreateDIBSection(s, &bi, DIB_RGB_COLORS, (void **)&g_bits, NULL, 0);
    g_f = fopen("EDGETST.TXT", "w"); if (!g_f || !bm) return 1;
    SelectObject(g_dc, bm);
    for (i = 0; i < 7; i++) g_c[i] = GetSysColor(IX[i]);
    fprintf(g_f, "colours"); for (i = 0; i < 7; i++) fprintf(g_f, " %c=%06lx", LT[i], g_c[i]); fprintf(g_f, "\n");
    for (e = 0; e < 16; e++)
        for (f = 0; f < 512; f++) {
            UINT fl = (f & 0x1F) | (f & 0x20 ? BF_MIDDLE : 0) | (f & 0x40 ? BF_SOFT : 0) | (f & 0x80 ? BF_FLAT : 0) | (f & 0x100 ? BF_MONO : 0) | BF_ADJUST; BOOL ok;
            clear(); SetRect(&r, 2, 1, W - 2, H - 2);
            ok = DrawEdge(g_dc, &r, e, fl); c = crc(txt);
            fprintf(g_f, "E%02x F%04x %d %08lx %ld,%ld,%ld,%ld\n", e, fl, ok, c, r.left, r.top, r.right, r.bottom);
            if (show == e * 512 + f) fprintf(g_f, "%s", txt);
        }
    ReleaseDC(NULL, s); fclose(g_f); (void)ctl;
    return 0;
}
