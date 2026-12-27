/*
 * dibtest.c - DIBTEST.EXE: drawing on DIB sections, to compare REXSHIM's
 *             emulation (src/shim/shimapi17.c, AlphaBlend in shimapi12.c)
 *             with a real GDI
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   DIBTEST FILE N [REXSHIM.DLL]   N random steps (copies with and without a
 *                                  raster operation, blends, pictures of 1 to 32
 *                                  bits whole and in bands, fills, gradients,
 *                                  single pixels, clipping, moved origins,
 *                                  SaveDC / RestoreDC, the program's own pixels)
 *                                  on three sections of 32 bits, one of 24 and
 *                                  one of 16; the section changed goes into FILE
 *                                  after each step, the fourth bytes after the
 *                                  colours.  With REXSHIM.DLL its
 *                                  functions are used: REX_TEST_NODIBSEC=1 makes
 *                                  it emulate the sections on any system.
 *   DIBTEST FILE N DLL|- few       the same with sections of 32, 32, 4, 8 and 4
 *                                  bits (colours that are filled in are ones the
 *                                  section has: GDI mixes others)
 *   DIBTEST FILE speed [DLL]       times of the usual calls, and how REXSHIM's
 *                                  colours for a display of few compare with
 *                                  GDI's, as text
 *
 * tools/dibcmp.py compares two files.
 *
 * Known limit of the emulation: what GDI drew is found by comparing, so where it
 * drew exactly the colour that was there the fourth byte of the pixel stays.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef HBITMAP (WINAPI *CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
typedef HGDIOBJ (WINAPI *SEL)(HDC, HGDIOBJ);
typedef BOOL (WINAPI *BLT)(HDC, int, int, int, int, HDC, int, int, DWORD);
typedef BOOL (WINAPI *AB)(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
typedef int (WINAPI *GSD)(HDC, HBITMAP, UINT, UINT, void *, BITMAPINFO *, UINT);
typedef int (WINAPI *SDI)(HDC, int, int, int, int, int, int, int, int, const void *, const BITMAPINFO *, UINT, DWORD);
typedef int (WINAPI *STD)(HDC, int, int, DWORD, DWORD, int, int, UINT, UINT, const void *, const BITMAPINFO *, UINT);
typedef int (WINAPI *FIL)(HDC, const RECT *, HBRUSH);
typedef BOOL (WINAPI *FLU)(void);
typedef BOOL (WINAPI *PBL)(HDC, int, int, int, int, DWORD);
typedef BOOL (WINAPI *ETO)(HDC, int, int, UINT, const RECT *, LPCSTR, UINT, const INT *);
typedef COLORREF (WINAPI *SPX)(HDC, int, int, COLORREF);
typedef COLORREF (WINAPI *GPX)(HDC, int, int);
typedef BOOL (WINAPI *ORG)(HDC, int, int, LPPOINT);
typedef BOOL (WINAPI *RDC)(HDC, int);
typedef int (WINAPI *ICR)(HDC, int, int, int, int);
typedef int (WINAPI *SCR)(HDC, HRGN);
typedef BOOL (WINAPI *GRF)(HDC, void *, ULONG, void *, ULONG, ULONG);
typedef LONG (WINAPI *BMB)(HBITMAP, LONG, void *);
typedef HBITMAP (WINAPI *CCB)(HDC, int, int);
static CDS cds; static SEL sel; static BLT blt; static AB ab; static GSD gdb, sdb; static SDI sdi; static STD std; static FIL fil; static FLU flu; static CCB ccb; static PBL pbl; static ETO eto; static SPX spx; static GPX gpx; static ORG org; static RDC rdc; static ICR icr; static SCR scr; static GRF grf; static BMB gbb, sbb;
static HMODULE shim;
static FARPROC fn(const char *dll, const char *n) { FARPROC p = shim ? GetProcAddress(shim, n) : NULL; if (!p) p = GetProcAddress(LoadLibraryA(dll), n); if (!p) printf("no %s\n", n); return p; }
static unsigned long sd = 4711; static int rnd(int n) { sd = sd * 1103515245UL + 12345UL; return (int)((sd >> 16) % (unsigned)n); }
#define W 100
#define H 80
static struct { HDC dc; HBITMAP bm; BYTE *bits; int bpp, td, st; } S[5];
static DWORD pic[W * H];
static struct { BITMAPINFOHEADER h; RGBQUAD q[256]; } pi;            /* a picture of few bits and its colours */
static int few, N32 = 3; static DWORD tab8[256];                     /* "few": sections 2 to 4 have 16 or 256 colours, 0x00RRGGBB */
static const DWORD tab4[16] = { 0, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0x808080, 0xC0C0C0, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF };
#define TAB(b) (S[b].bpp == 4 ? tab4 : tab8)
static COLORREF anyc(void) { COLORREF c = ((DWORD)rnd(256) << 16) | ((DWORD)rnd(256) << 8) | rnd(256); return c; }
static COLORREF fillc(int b) { DWORD c; if (S[b].bpp > 8) return anyc(); c = TAB(b)[rnd(1 << S[b].bpp)]; return RGB(c >> 16 & 255, c >> 8 & 255, c & 255); }       /* one the section has */
static void hdr(BITMAPINFO *b, int w, int h, int bpp) { memset(b, 0, sizeof *b); b->bmiHeader.biSize = sizeof b->bmiHeader; b->bmiHeader.biWidth = w; b->bmiHeader.biHeight = h; b->bmiHeader.biPlanes = 1; b->bmiHeader.biBitCount = (WORD)bpp; }
static DWORD premul(void) { DWORD a = rnd(3) ? (DWORD)rnd(256) : rnd(2) ? 255 : 0; return (a << 24) | ((DWORD)(rnd(256) * a / 255) << 16) | ((DWORD)(rnd(256) * a / 255) << 8) | (rnd(256) * a / 255); }
static double ms(LARGE_INTEGER *a) { LARGE_INTEGER b, f; QueryPerformanceCounter(&b); QueryPerformanceFrequency(&f); return (double)(b.LowPart - a->LowPart) * 1000.0 / (double)f.LowPart; }
static void speed(FILE *o)
{
    LARGE_INTEGER t; BITMAPINFO bi; HDC s = GetDC(NULL), m = CreateCompatibleDC(s); HBITMAP b = ccb(s, 400, 300), dib; DWORD *px, *q = (DWORD *)malloc(400 * 300 * 4), *r = (DWORD *)malloc(400 * 300 * 4); void *bits; int i, k, same = 0, n = 400 * 300; HDC dd = CreateCompatibleDC(s); HGDIOBJ ob, od;
    GSD g0 = (GSD)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "GetDIBits"), s0 = (GSD)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "SetDIBits");
    fprintf(o, "display: %d planes, %d bits\n", GetDeviceCaps(s, PLANES), GetDeviceCaps(s, BITSPIXEL)); hdr(&bi, 400, -300, 32);
    dib = cds(s, &bi, DIB_RGB_COLORS, &bits, NULL, 0); px = (DWORD *)bits; if (!dib) { fprintf(o, "no DIB section\n"); return; }
    od = sel(dd, dib);
#define T(what, x) QueryPerformanceCounter(&t); for (k = 0; k < 5; k++) { x; } GdiFlush(); fprintf(o, "%-52s %7.2f ms\n", what, ms(&t) / 5); fflush(o);
    for (i = 0; i < n; i++) px[i] = q[i] = ((DWORD)rnd(256) << 16) | ((DWORD)rnd(256) << 8) | rnd(256);
    T("SetDIBits, 400 x 300 of 32 bits, GDI", s0(s, b, 0, 300, q, &bi, 0)) g0(s, b, 0, 300, r, &bi, 0);
    T("GetDIBits, GDI", g0(s, b, 0, 300, r, &bi, 0))
    T("SetDIBits, REXSHIM", sdb(s, b, 0, 300, q, &bi, 0)) g0(s, b, 0, 300, q, &bi, 0);
    for (i = 0; i < n; i++) same += ((q[i] ^ r[i]) & 0xFFFFFF) == 0;
    fprintf(o, "random colours: %d of %d found as GDI does\n", same, n);
    gdb(s, b, 0, 300, r, &bi, 0); for (i = same = 0; i < n; i++) same += ((q[i] ^ r[i]) & 0xFFFFFF) == 0; fprintf(o, "GetDIBits: %d of %d as GDI's\n", same, n);
    T("GetDIBits, REXSHIM", gdb(s, b, 0, 300, r, &bi, 0))
    ob = sel(m, b);
    T("BitBlt section to bitmap, nothing changed", blt(m, 0, 0, 400, 300, dd, 0, 0, SRCCOPY))
    T("the same, every pixel changed before", { for (i = 0; i < n; i++) px[i] = px[i] * 5 + 1; blt(m, 0, 0, 400, 300, dd, 0, 0, SRCCOPY); })
    T("the same, a smooth picture", { for (i = 0; i < n; i++) px[i] = ((DWORD)(i % 400 + k) >> 1) * 0x010101UL; blt(m, 0, 0, 400, 300, dd, 0, 0, SRCCOPY); })
    T("StretchDIBits to the screen", sdi(s, 0, 0, 400, 300, 0, 0, 400, 300, px, &bi, 0, SRCCOPY))
    for (i = 0; i < n; i++) px[i] = 0; for (i = 0; i < 40 * 300; i++) px[i] = 0x40404040UL;
    T("AlphaBlend, a tenth not empty, to a bitmap", ab(m, 0, 0, 400, 300, dd, 0, 0, 400, 300, 0x01FF0000UL))
    for (i = 0; i < n; i++) px[i] = 0x80402010UL;
    T("AlphaBlend, all of it", ab(m, 0, 0, 400, 300, dd, 0, 0, 400, 300, 0x01FF0000UL))
    sel(m, ob); sel(dd, od); fprintf(o, "end\n");
}
int main(int c, char **v)
{
    BITMAPINFO bi; HDC s; int i, n, k, x, y, w, h, a, b, op; FILE *o; char mt[16];
    if (c < 3) return 1;
    if (c > 4 && !strcmp(v[4], "few")) { few = 1; N32 = 2; }
    if (c > 3 && strcmp(v[3], "-")) { shim = LoadLibraryA(v[3]); if (!shim) { printf("no %s\n", v[3]); return 1; } }
    cds = (CDS)fn("GDI32.DLL", "CreateDIBSection"); sel = (SEL)fn("GDI32.DLL", "SelectObject"); blt = (BLT)fn("GDI32.DLL", "BitBlt"); ab = (AB)fn("MSIMG32.DLL", "AlphaBlend"); gdb = (GSD)fn("GDI32.DLL", "GetDIBits"); sdb = (GSD)fn("GDI32.DLL", "SetDIBits");
    sdi = (SDI)fn("GDI32.DLL", "StretchDIBits"); std = (STD)fn("GDI32.DLL", "SetDIBitsToDevice"); fil = (FIL)fn("USER32.DLL", "FillRect"); flu = (FLU)fn("GDI32.DLL", "GdiFlush"); ccb = (CCB)fn("GDI32.DLL", "CreateCompatibleBitmap");
    pbl = (PBL)fn("GDI32.DLL", "PatBlt"); eto = (ETO)fn("GDI32.DLL", "ExtTextOutA"); spx = (SPX)fn("GDI32.DLL", "SetPixel"); gpx = (GPX)fn("GDI32.DLL", "GetPixel"); org = (ORG)fn("GDI32.DLL", "SetViewportOrgEx"); rdc = (RDC)fn("GDI32.DLL", "RestoreDC"); icr = (ICR)fn("GDI32.DLL", "IntersectClipRect"); scr = (SCR)fn("GDI32.DLL", "SelectClipRgn"); grf = (GRF)fn("MSIMG32.DLL", "GradientFill"); gbb = (BMB)fn("GDI32.DLL", "GetBitmapBits"); sbb = (BMB)fn("GDI32.DLL", "SetBitmapBits");
    if (!strcmp(v[2], "speed")) { if ((o = fopen(v[1], "w")) != NULL) { speed(o); fclose(o); } return 0; }
    n = atoi(v[2]); o = fopen(v[1], "wb"); sprintf(mt, "%.8s.TXT", "DIBTEST"); if (!o) return 1;
    s = GetDC(NULL);
    for (i = 0; i < 256; i++) tab8[i] = i < 216 ? (DWORD)(i / 36 * 51) << 16 | (DWORD)(i / 6 % 6 * 51) << 8 | (DWORD)(i % 6 * 51) : anyc();
    for (i = 0; i < 5; i++) { S[i].bpp = i == 4 ? 16 : i == 3 ? 24 : 32; if (few && i >= 2) S[i].bpp = i == 3 ? 8 : 4; S[i].td = i & 1; S[i].st = (W * S[i].bpp + 31) / 32 * 4; hdr((BITMAPINFO *)&pi, W, S[i].td ? -H : H, S[i].bpp); for (k = 0; S[i].bpp <= 8 && k < 1 << S[i].bpp; k++) memcpy(&pi.q[k], &TAB(i)[k], 4); S[i].bm = cds(s, (BITMAPINFO *)&pi, DIB_RGB_COLORS, (void **)&S[i].bits, NULL, 0); S[i].dc = CreateCompatibleDC(s); if (!S[i].bm) { printf("section %d not made\n", i); return 1; } sel(S[i].dc, S[i].bm); }
    for (i = 0; i < n; i++) {
        BYTE line[W * 3 + 4]; int row;
        a = rnd(5); b = rnd(5); op = rnd(18); x = rnd(W + 20) - 10; y = rnd(H + 20) - 10; w = 1 + rnd(W); h = 1 + rnd(H);
        switch (op) {
        case 0:                                         /* the program's own pixels */
            flu(); for (k = 0; k < 400; k++) { int px = rnd(W), py = rnd(H); DWORD p = premul(); BYTE *q = S[b].bits + (S[b].td ? py : H - 1 - py) * S[b].st; if (S[b].bpp == 32) ((DWORD *)q)[px] = p; else if (S[b].bpp == 24) memcpy(q + px * 3, &p, 3); else if (S[b].bpp == 8) q[px] = (BYTE)p; else if (S[b].bpp == 4) q[px / 2] = (BYTE)(px & 1 ? (q[px / 2] & 0xF0) | (p & 15) : (q[px / 2] & 15) | (p & 15) << 4); else ((WORD *)q)[px] = (WORD)(p & 0x7FFF); } break;
        case 1: case 2: blt(S[b].dc, x, y, w, h, S[a].dc, rnd(30) - 5, rnd(30) - 5, SRCCOPY); break;
        case 3: case 4:                                 /* premultiplied pixels of their own, blended */
            flu(); if (a >= N32) a = 0; if (b == 4 && !few) b = 3; if (a == b) b = (a + 1) & 3;
            for (k = 0; k < W * H; k++) ((DWORD *)(S[a].bits + k / W * S[a].st))[k % W] = k % 7 == 0 || (k % W >= 30 && k / 64 % 3) ? premul() : 0;   /* must not depend on what is there: blends round differently */
            { int sx = rnd(20), sy = rnd(20); if (w > W - sx) w = W - sx; if (h > H - sy) h = H - sy; ab(S[b].dc, x, y, w, h, S[a].dc, sx, sy, w, h, ((DWORD)(rnd(3) ? 1 : 0) << 24) | ((DWORD)(rnd(2) ? 255 : rnd(256)) << 16)); } break;
        case 5: case 6: { int td = rnd(2), sy; for (k = 0; k < W * H; k++) pic[k] = premul(); hdr(&bi, W, td ? -H : H, 32); if (td) { sy = 0; h = H; } else sy = rnd(H - h + 1); if (rnd(2)) std(S[b].dc, x, y, w, h, 0, sy, 0, H, pic, &bi, 0); else { int sx = rnd(W - w + 1); sdi(S[b].dc, x, y, w, h, sx, sy, w, h, pic, &bi, 0, SRCCOPY); } } break;
        case 7: { RECT r; HBRUSH br = CreateSolidBrush(fillc(b)); SetRect(&r, x, y, x + w, y + h); fil(S[b].dc, &r, br); DeleteObject(br); } break;
        case 8: scr(S[b].dc, NULL); if (rnd(3)) icr(S[b].dc, rnd(40), rnd(40), 50 + rnd(60), 45 + rnd(40)); break;
        case 9: hdr(&bi, W, rnd(2) ? H : -H, 32); if (a >= N32) a = N32 - 1; if (b >= N32) b = N32 - 2; gdb(s, S[a].bm, 0, H, pic, &bi, 0); if (rnd(2)) for (k = 0; k < W * H; k++) pic[k] = (pic[k] & 0xFF000000UL) | (pic[k] << 8 & 0xFFFF00UL) | (pic[k] >> 16 & 0xFF); sdb(s, S[b].bm, 0, H, pic, &bi, 0); break;
        case 10: { static const DWORD r[4] = { BLACKNESS, WHITENESS, DSTINVERT, PATCOPY }; HBRUSH br = CreateSolidBrush(fillc(b)); HGDIOBJ q = SelectObject(S[b].dc, br); pbl(S[b].dc, x, y, w, h, r[rnd(4)]); SelectObject(S[b].dc, q); DeleteObject(br); } break;
        case 11: { RECT r; SetBkColor(S[b].dc, fillc(b)); SetRect(&r, x, y, x + w, y + h); eto(S[b].dc, x, y, ETO_OPAQUE | (rnd(2) ? ETO_CLIPPED : 0), &r, "", 0, NULL); } break;
        case 12: scr(S[a].dc, NULL); for (k = 0; k < 60; k++) { COLORREF c = gpx(S[a].dc, rnd(W + 6) - 3, rnd(H + 6) - 3); int px = rnd(W + 6) - 3, py = rnd(H + 6) - 3; COLORREF e = anyc(); spx(S[b].dc, px, py, c == CLR_INVALID || (k & 1) ? e : c); } break;
        case 13: org(S[b].dc, rnd(3) ? 0 : rnd(30) - 15, rnd(3) ? 0 : rnd(30) - 15, NULL); break;
        case 14: { RECT r; HBRUSH br = CreateSolidBrush(fillc(b)); int n0 = SaveDC(S[b].dc); org(S[b].dc, rnd(20) - 10, rnd(20) - 10, NULL); icr(S[b].dc, rnd(40), rnd(40), 50 + rnd(60), 45 + rnd(40)); SetRect(&r, x, y, x + w, y + h); fil(S[b].dc, &r, br); rdc(S[b].dc, rnd(2) ? n0 : -1); SetRect(&r, x + 5, y + 5, x + 9, y + 8); fil(S[b].dc, &r, br); DeleteObject(br); } break;
        case 15: {                                      /* a picture of 1 to 24 bits, whole or in two bands */
            static const int bpps[5] = { 1, 4, 8, 16, 24 }; int bpp = bpps[rnd(5)], st = (W * bpp + 31) / 32 * 4, td = rnd(2), sy, sx; BYTE *q = (BYTE *)pic;
            hdr((BITMAPINFO *)&pi, W, td ? -H : H, bpp); for (k = 0; k < 256; k++) { COLORREF c = anyc(); memcpy(&pi.q[k], &c, 4); } for (k = 0; k < st * H; k++) q[k] = (BYTE)rnd(256);
            sx = rnd(W - w + 1); if (td) { sy = 0; h = H; } else sy = rnd(H - h + 1);
            if (rnd(2)) sdi(S[b].dc, x, y, w, h, sx, sy, w, h, pic, (BITMAPINFO *)&pi, 0, SRCCOPY);
            else if (td || rnd(2)) std(S[b].dc, x, y, w, h, sx, sy, 0, H, pic, (BITMAPINFO *)&pi, 0);
            else { int c = 1 + rnd(H - 1); std(S[b].dc, x, y, w, h, sx, sy, 0, c, pic, (BITMAPINFO *)&pi, 0); std(S[b].dc, x, y, w, h, sx, sy, c, H - c, q + st * c, (BITMAPINFO *)&pi, 0); }
        } break;
        case 16: { static const DWORD r[3] = { SRCAND, SRCPAINT, SRCINVERT }; if (S[a].bpp != S[b].bpp || a == b) a = few ? (b == 3 ? 3 : b < 2 ? 1 - b : 6 - b) : b < 3 ? (b + 1) % 3 : b; if (a != b) blt(S[b].dc, x, y, w, h, S[a].dc, rnd(30) - 5, rnd(30) - 5, r[rnd(3)]); } break;
        case 17: if (rnd(2)) { struct { LONG x, y; USHORT r, g, b, a; } v2[2]; ULONG m2[2] = { 0, 1 }; if (b >= N32) b = 0; for (k = 0; k < 2; k++) { v2[k].x = k ? x + w : x; v2[k].y = k ? y + h : y; v2[k].r = (USHORT)(rnd(256) << 8); v2[k].g = (USHORT)(rnd(256) << 8); v2[k].b = (USHORT)(rnd(256) << 8); v2[k].a = 0; } grf(S[b].dc, v2, 2, m2, 1, rnd(2)); }
            else { int wb = (W * S[b].bpp + 15) / 16 * 2, n1 = rnd(wb * H / 12) * 12; BYTE *q = (BYTE *)pic; flu(); if (rnd(2)) { gbb(S[b].bm, n1, q); for (k = 0; k < n1; k += 5) q[k] = 0x55; } else for (k = 0; k < n1; k++) q[k] = (BYTE)rnd(256); if (S[b].bpp == 16) for (k = 1; k < n1; k += 2) q[k] &= 0x7F; sbb(S[b].bm, n1, q); } break;
        }
        flu(); fputc(op, o); fputc(b, o);
        for (row = 0; row < H; row++) { const BYTE *q = S[b].bits + (S[b].td ? row : H - 1 - row) * S[b].st; if (S[b].bpp == 32) { for (k = 0; k < W; k++) memcpy(line + k * 3, q + k * 4, 3); fwrite(line, 3, W, o); } else if (S[b].bpp == 24) fwrite(q, 3, W, o); else if (S[b].bpp <= 8) { for (k = 0; k < W; k++) memcpy(line + k * 3, &TAB(b)[S[b].bpp == 8 ? q[k] : k & 1 ? q[k / 2] & 15 : q[k / 2] >> 4], 3); fwrite(line, 3, W, o); } else { for (k = 0; k < W; k++) { WORD v2 = ((const WORD *)q)[k]; line[k * 3] = (BYTE)(v2 << 3 & 0xF8); line[k * 3 + 1] = (BYTE)(v2 >> 2 & 0xF8); line[k * 3 + 2] = (BYTE)(v2 >> 7 & 0xF8); } fwrite(line, 3, W, o); } }
        for (row = 0; row < H; row++) { const BYTE *q = S[b].bits + (S[b].td ? row : H - 1 - row) * S[b].st; for (k = 0; k < W; k++) line[k] = (BYTE)(S[b].bpp == 32 ? q[k * 4 + 3] : 0); fwrite(line, 1, W, o); }
        /* which of two colours as near is taken depends on the system: start afresh */
        if (S[b].bpp <= 8 && op != 0) { flu(); for (k = 0; k < S[b].st * H; k++) S[b].bits[k] = (BYTE)rnd(256); }
    }
    fclose(o); printf("%d steps\n", n);
    return 0;
}
