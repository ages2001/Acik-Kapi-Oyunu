/*
 * gbbtest.c - RetroExtender probe: GetBitmapBits and SetBitmapBits of a DIB section
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * GBBTEST output-file
 *
 * Sections of 32 and 24 bits, the bottom row first and the top row first; what
 * the two functions say, which row comes first, whether the section has what
 * was set.  Windows NT: every byte, the top row first.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef HBITMAP (WINAPI *P_CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
int main(int argc, char **argv)
{
    P_CDS cds; static BYTE a[300 * 200 * 4], b[300 * 200 * 4]; FILE *f; int i, k, y; static const struct { int w, h, bpp; } t[] = { { 8, 4, 32 }, { 8, -4, 32 }, { 5, 4, 24 }, { 200, 100, 32 }, { 200, -100, 32 } };
    cds = (P_CDS)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "CreateDIBSection");      /* (Windows NT 3.1 has none; through REX it has) */
    if (argc < 2 || !(f = fopen(argv[1], "w"))) return 2;
    fprintf(f, "GBBTEST  host GetVersion=0x%08lx\n", (unsigned long)GetVersion());
    for (i = 0; i < 5; i++) {
        BITMAPINFO bi; void *p = NULL; HBITMAP h; BITMAP o; LONG n, r; int ah = t[i].h < 0 ? -t[i].h : t[i].h, st = (t[i].w * t[i].bpp + 31) / 32 * 4, up, dn;
        memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = t[i].w; bi.bmiHeader.biHeight = t[i].h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = (WORD)t[i].bpp;
        h = !cds ? NULL : cds(NULL, &bi, DIB_RGB_COLORS, &p, NULL, 0); if (!h || !p) { fprintf(f, "no section\n"); continue; }
        for (k = 0; k < st * ah; k++) ((BYTE *)p)[k] = (BYTE)(k / st + 1);                /* row k in memory holds k + 1 */
        memset(&o, 0, sizeof o); GetObjectA(h, sizeof o, &o); memset(a, 0xEE, sizeof a);
        SetLastError(0); n = GetBitmapBits(h, st * ah, a);
        for (up = dn = 1, y = 0; y < ah; y++) { if (a[y * st] != (BYTE)(y + 1)) dn = 0; if (a[y * st] != (BYTE)(ah - y)) up = 0; }
        fprintf(f, "%4dx%-4d %2d bits, %d bytes a row: Get %ld of %d (error %lu), rows %s;", t[i].w, t[i].h, t[i].bpp, (int)o.bmWidthBytes, (long)n, st * ah, (unsigned long)GetLastError(), dn ? "as in memory" : up ? "turned round" : "WRONG");
        for (k = 0; k < st * ah; k++) b[k] = (BYTE)(0x40 + k / st);
        SetLastError(0); r = SetBitmapBits(h, st * ah, b); GdiFlush();
        for (up = dn = 1, y = 0; y < ah; y++) { if (((BYTE *)p)[y * st] != (BYTE)(0x40 + y)) dn = 0; if (((BYTE *)p)[y * st] != (BYTE)(0x40 + ah - 1 - y)) up = 0; }
        fprintf(f, " Set %ld (error %lu), rows %s\n", (long)r, (unsigned long)GetLastError(), dn ? "as given" : up ? "turned round" : "NOT THERE"); fflush(f);
        DeleteObject(h);
    }
    fprintf(f, "end\n"); fclose(f); return 0;
}
