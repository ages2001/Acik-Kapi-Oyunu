/*
 * RetroExtender - DIBHDR: which bitmap headers GDI32 and USER32 take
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
 *   DIBHDR [OUT.TXT]        (default DIBHDR.TXT)
 *
 * Every function that takes a BITMAPINFO, with headers of 40 (BITMAPINFO-
 * HEADER), 52, 56, 108 (BITMAPV4HEADER) and 124 bytes (BITMAPV5HEADER), as
 * BI_RGB and with colour masks, of 32, 16 and 8 bits; and a bitmap like the
 * DIB section in a memory DC (CreateCompatibleBitmap).  Run by itself it says
 * what the system does (NT 4.0 SP1: docs/NT4-NOTES.md), run by REXLDR what a
 * program gets.  The last line counts what a program of today cannot do.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef HBITMAP (WINAPI *P_CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
typedef struct { DWORD d[31]; DWORD c[320]; } HX;
static FILE *o; static HX x; static BITMAPINFO *bi = (BITMAPINFO *)&x; static BITMAPINFOHEADER *h = (BITMAPINFOHEADER *)&x;
static const int SZ[] = { 40, 52, 56, 108, 124 }; static int g_bad; static P_CDS cds;
static HDC sc, t; static HBITMAP dd, w; static RECT rc;
static const char *ok(int c) { if (!c) g_bad++; return c ? "ok" : "BAD"; }

static void head(int sz, int comp, int bpp, int hh)
{
    int i;
    memset(&x, 0, sizeof x); h->biSize = sz; h->biWidth = 4; h->biHeight = hh; h->biPlanes = 1; h->biBitCount = (WORD)bpp; h->biCompression = comp;
    if (comp == BI_BITFIELDS) { x.d[10] = bpp == 16 ? 0xF800 : 0xFF0000; x.d[11] = bpp == 16 ? 0x07E0 : 0xFF00; x.d[12] = bpp == 16 ? 0x1F : 0xFF; if (sz >= 56 && bpp == 32) x.d[13] = 0xFF000000UL; }
    if (sz >= 108) x.d[14] = 0x73524742UL;             /* LCS_sRGB */
    if (bpp <= 8) { DWORD *c = (DWORD *)((char *)&x + sz); for (i = 0; i < 1 << bpp; i++) c[i] = i == 1 ? 0xFF0000UL : i == 2 ? 0x00FF00UL : i == 3 ? 0x0000FFUL : 0; }
}
static void white(void) { FillRect(t, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH)); }
static COLORREF first(HBITMAP b) { HDC m = CreateCompatibleDC(sc); HGDIOBJ p = SelectObject(m, b); COLORREF c = p ? GetPixel(m, 0, 0) : CLR_INVALID; if (p) SelectObject(m, p); DeleteDC(m); return c; }

static void one(int sz, int comp, int bpp)
{
    DWORD px[8]; const void *p = px; COLORREF want = RGB(255, 0, 0); void *bits = NULL; HBITMAP b; int i, r; DWORD st = bpp == 32 ? 16 : bpp == 16 ? 8 : 4;
    for (i = 0; i < 8; i++) px[i] = bpp == 32 ? 0x80FF0000UL : bpp == 16 ? (comp ? 0xF800F800UL : 0x7C007C00UL) : 0x01010101UL;
    fprintf(o, "header %3d %-9s %2d bits:", sz, comp ? "BITFIELDS" : "RGB", bpp);
    head(sz, comp, bpp, -2);
    if (cds) {
        b = cds(sc, bi, DIB_RGB_COLORS, &bits, NULL, 0); if (b && bits) { memcpy(bits, px, st * 2); GdiFlush(); }
        fprintf(o, " CreateDIBSection %s", ok(b && first(b) == want));
        if (b) {
            HDC m = CreateCompatibleDC(sc), n; HGDIOBJ q = SelectObject(m, b); HBITMAP l = CreateCompatibleBitmap(m, 4, 4); DIBSECTION ds; int g;
            memset(&ds, 0, sizeof ds); g = l ? GetObjectA(l, sizeof ds, &ds) : 0;
            fprintf(o, ", one like it %s", ok(l && ds.dsBm.bmBitsPixel == bpp));
            if (l) { n = CreateCompatibleDC(sc); SelectObject(n, l); BitBlt(n, 0, 0, 4, 2, m, 0, 0, SRCCOPY); GdiFlush(); fprintf(o, " %06lx (GetObject %d, compression %lu)", GetPixel(n, 0, 0), g, ds.dsBmih.biCompression); DeleteDC(n); DeleteObject(l); }
            SelectObject(m, q); DeleteDC(m); DeleteObject(b);
        }
    }
    head(sz, comp, bpp, -2); b = CreateDIBitmap(sc, h, CBM_INIT, p, bi, DIB_RGB_COLORS); fprintf(o, "; CreateDIBitmap %s", ok(b && first(b) == want)); if (b) DeleteObject(b);
    white(); head(sz, comp, bpp, -2); r = SetDIBitsToDevice(t, 0, 0, 4, 2, 0, 0, 0, 2, p, bi, DIB_RGB_COLORS); fprintf(o, "; ToDevice %s", ok(r == 2 && GetPixel(t, 1, 1) == want));
    white(); head(sz, comp, bpp, -2); r = StretchDIBits(t, 0, 0, 8, 4, 0, 0, 4, 2, p, bi, DIB_RGB_COLORS, SRCCOPY); fprintf(o, "; Stretch %s", ok(r > 0 && GetPixel(t, 1, 1) == want));
    head(sz, comp, bpp, -2); r = SetDIBits(sc, w, 0, 2, p, bi, DIB_RGB_COLORS); fprintf(o, "; SetDIBits %s", ok(r == 2 && first(w) == want));
    {   /* back again, the header and what belongs behind it at its place */
        DWORD all[16]; int good; memset(all, 0xEE, sizeof all); head(sz, comp, bpp, 2); if (bpp <= 8) memset((char *)&x + sz, 0x77, 1024);
        r = GetDIBits(sc, w, 0, 2, all, bi, DIB_RGB_COLORS); good = r == 2 && h->biSize == (DWORD)sz;
        if (bpp == 32) good = good && (all[0] & 0xFFFFFF) == 0xFF0000UL;
        else if (bpp == 16) good = good && (all[0] & 0xFFFF) == (comp ? x.d[10] : 0x7C00UL) && (!comp || x.d[10] == 0xF800 || x.d[10] == 0x7C00);     /* (the masks are GDI's choice) */
        else good = good && (((DWORD *)((char *)&x + sz))[all[0] & 255] & 0xFFFFFF) == 0xFF0000UL;
        fprintf(o, "; GetDIBits %s (%d lines, header %lu, pixel %08lx)", ok(good), r, h->biSize, all[0]);
    }
    fprintf(o, "\n"); fflush(o);
}

int main(int c, char **v)
{
    static const int F[][2] = { { 0, 32 }, { 3, 32 }, { 0, 16 }, { 3, 16 }, { 0, 8 } }; int i, k; HGDIOBJ old;
    o = fopen(c > 1 ? v[1] : "DIBHDR.TXT", "w"); if (!o) return 1;
    cds = (P_CDS)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "CreateDIBSection");
    sc = GetDC(NULL); t = CreateCompatibleDC(sc); dd = CreateCompatibleBitmap(sc, 8, 8); w = CreateCompatibleBitmap(sc, 4, 2); SetRect(&rc, 0, 0, 8, 8);
    fprintf(o, "Windows %lu.%lu, display of %d bits, %d planes\n", GetVersion() & 255, (GetVersion() >> 8) & 255, GetDeviceCaps(sc, BITSPIXEL), GetDeviceCaps(sc, PLANES));
    old = SelectObject(t, dd); (void)old;
    for (k = 0; k < 5; k++) for (i = 0; i < 5; i++) one(SZ[i], F[k][0], F[k][1]);
    fprintf(o, "%d wrong\n", g_bad); fclose(o);
    return g_bad != 0;
}
