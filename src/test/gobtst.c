/*
 * RetroExtender - GOBTST: what GetObject says of a DIB section
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 *   GOBTST [OUT.TXT]        (default GOBTST.TXT)
 *
 * A section of each depth, BI_RGB and with masks; Delphi's TBitmap takes one
 * of 32 bits for such a one only when the answer says BI_RGB again.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef HBITMAP (WINAPI *P_CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
typedef struct { BITMAP bm; BITMAPINFOHEADER h; DWORD mask[3]; HANDLE s; DWORD off; } DS;
int main(int ac, char **av)
{
    static struct { BITMAPINFOHEADER h; DWORD c[256]; } b; static const int bpp[] = { 1, 4, 8, 16, 24, 32, 16, 32 };
    FILE *o = fopen(ac > 1 ? av[1] : "GOBTST.TXT", "w"); P_CDS cds = (P_CDS)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "CreateDIBSection"); HDC dc = GetDC(NULL); int i, bad = 0;
    if (!cds) { fprintf(o, "no CreateDIBSection\n"); fclose(o); return 1; }
    for (i = 0; i < 8; i++) {
        void *p = NULL; HBITMAP h; DS d; int n, w, ok; memset(&b, 0, sizeof b); memset(&d, 0xEE, sizeof d);
        b.h.biSize = 40; b.h.biWidth = 10; b.h.biHeight = 6; b.h.biPlanes = 1; b.h.biBitCount = (WORD)bpp[i];
        if (i == 6) { b.h.biCompression = BI_BITFIELDS; b.c[0] = 0xF800; b.c[1] = 0x7E0; b.c[2] = 0x1F; }
        if (i == 7) { b.h.biCompression = BI_BITFIELDS; b.c[0] = 0xFF0000; b.c[1] = 0xFF00; b.c[2] = 0xFF; }
        h = cds(dc, (BITMAPINFO *)&b, DIB_RGB_COLORS, &p, NULL, 0);
        for (w = 0; w < 2; w++) {
            n = h ? w ? GetObjectW(h, 84, &d) : GetObjectA(h, 84, &d) : 0;
            ok = h && p && n == 84 && d.bm.bmBits == p && d.h.biBitCount == bpp[i] && d.h.biHeight == 6 && d.h.biCompression == b.h.biCompression;
            bad += !ok;
            fprintf(o, "%2d bits %s %c: %s size %d bits %d planes %d bpp %d | head %lu %ldx%ld %d bpp compression %lu image %lu used %lu masks %lx %lx %lx  %s\n", bpp[i], b.h.biCompression ? "masks" : "rgb  ", w ? 'W' : 'A', h ? "made" : "NONE", n,
                p && d.bm.bmBits == p, d.bm.bmPlanes, d.bm.bmBitsPixel, d.h.biSize, d.h.biWidth, d.h.biHeight, d.h.biBitCount, d.h.biCompression, d.h.biSizeImage, d.h.biClrUsed, d.mask[0], d.mask[1], d.mask[2], ok ? "ok" : "OTHER");
        }
        if (h) DeleteObject(h);
    }
    fprintf(o, "%d wrong\n", bad); fclose(o); return bad;
}
