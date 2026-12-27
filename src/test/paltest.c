/*
 * paltest.c - RetroExtender probe: DIB sections of 1, 4 and 8 bits
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * PALTEST output-file
 *
 * Two sections of 152 x 32 pixels for each depth (8 bits with 24 colours - as
 * Winamp's visualisation - with none named and with 256; 4 bits; 1 bit).  What
 * the program writes, what GDI draws (a brush, BLACKNESS, WHITENESS, DSTINVERT,
 * SetPixel), GetDIBits in the own format, in 24 and in 32 bits, SetDIBits, BitBlt
 * between the two with four raster operations and within one, a new colour
 * table; at the end whether the process heap is whole.  Then the same calls under
 * a clip region of many rectangles, for sections of every depth, with a moved
 * origin as well.  Pixels as sums (Adler-32) or as bytes: the text of two systems
 * can be compared.
 *
 * With PALTEST_SHIM in the environment the functions are REXSHIM.DLL's (Wine:
 * REX_TEST_NODIBSEC=1 as well), else the ones the program was bound to.
 * Wine 9 and NT 3.1 with REX agree, except: 24-bit pixels to 256 colours (Wine
 * looks the nearest one up in a table of 5 bits a component, one step off now
 * and then), the unused byte at the end of a 1-bit row, and an overlapping
 * 1-bit BitBlt, which is wrong in Wine (1084 of 4864 pixels).
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 152
#define H 32
typedef BOOL (WINAPI *P_BB)(HDC, int, int, int, int, HDC, int, int, DWORD);
typedef HDC (WINAPI *P_CC)(HDC);
typedef HBITMAP (WINAPI *P_CD)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
typedef HBRUSH (WINAPI *P_CB)(COLORREF);
typedef BOOL (WINAPI *P_DD)(HDC);
typedef BOOL (WINAPI *P_DO)(HGDIOBJ);
typedef BOOL (WINAPI *P_GF)(void);
typedef UINT (WINAPI *P_GT)(HDC, UINT, UINT, RGBQUAD *);
typedef int (WINAPI *P_GB)(HDC, HBITMAP, UINT, UINT, void *, BITMAPINFO *, UINT);
typedef int (WINAPI *P_GO)(HGDIOBJ, int, void *);
typedef COLORREF (WINAPI *P_GP)(HDC, int, int);
typedef BOOL (WINAPI *P_PB)(HDC, int, int, int, int, DWORD);
typedef HGDIOBJ (WINAPI *P_SO)(HDC, HGDIOBJ);
typedef UINT (WINAPI *P_ST)(HDC, UINT, UINT, const RGBQUAD *);
typedef int (WINAPI *P_SB)(HDC, HBITMAP, UINT, UINT, const void *, const BITMAPINFO *, UINT);
typedef COLORREF (WINAPI *P_SP)(HDC, int, int, COLORREF);
typedef int (WINAPI *P_FR)(HDC, const RECT *, HBRUSH);
typedef int (WINAPI *P_SR)(HDC, HRGN);
typedef int (WINAPI *P_SS)(HDC, int, int, int, int, int, int, int, int, const void *, const BITMAPINFO *, UINT, DWORD);
typedef BOOL (WINAPI *P_VO)(HDC, int, int, POINT *);
static P_BB p_BitBlt; static P_CC p_CreateCompatibleDC; static P_CD p_CreateDIBSection; static P_CB p_CreateSolidBrush;
static P_DD p_DeleteDC; static P_DO p_DeleteObject; static P_GF p_GdiFlush; static P_GT p_GetDIBColorTable; static P_GB p_GetDIBits;
static P_GO p_GetObjectA; static P_GP p_GetPixel; static P_PB p_PatBlt; static P_SO p_SelectObject; static P_ST p_SetDIBColorTable;
static P_SB p_SetDIBits; static P_SP p_SetPixel; static P_FR p_FillRect; static P_SR p_SelectClipRgn; static P_SS p_StretchDIBits; static P_VO p_SetViewportOrgEx;
static HMODULE shim; static FILE *out;

static FARPROC pick(const char *name, FARPROC own) { FARPROC p = shim ? GetProcAddress(shim, name) : NULL; return p ? p : own; }
#define PICK(t, n) p_##n = (t)pick(#n, (FARPROC)n)
static void bindall(void)
{
    shim = getenv("PALTEST_SHIM") ? LoadLibraryA("REXSHIM.DLL") : NULL;
    PICK(P_BB, BitBlt); PICK(P_CC, CreateCompatibleDC); PICK(P_CD, CreateDIBSection); PICK(P_CB, CreateSolidBrush);
    PICK(P_DD, DeleteDC); PICK(P_DO, DeleteObject); PICK(P_GF, GdiFlush); PICK(P_GT, GetDIBColorTable); PICK(P_GB, GetDIBits);
    PICK(P_GO, GetObjectA); PICK(P_GP, GetPixel); PICK(P_PB, PatBlt); PICK(P_SO, SelectObject); PICK(P_ST, SetDIBColorTable);
    PICK(P_SB, SetDIBits); PICK(P_SP, SetPixel); PICK(P_FR, FillRect);
    PICK(P_SR, SelectClipRgn); PICK(P_SS, StretchDIBits); PICK(P_VO, SetViewportOrgEx);
}
static DWORD sum(const void *v, int n)
{
    const BYTE *p = (const BYTE *)v; DWORD a = 1, b = 0;
    while (n-- > 0) { a = (a + *p++) % 65521; b = (b + a) % 65521; }
    return b << 16 | a;
}
static void bytes(const char *t, const BYTE *p, int n)
{
    fprintf(out, "%s", t);
    while (n-- > 0) fprintf(out, " %02x", *p++);
    fprintf(out, "\n");
}
static BITMAPINFO *head(int h, int bpp, int nc)
{
    static DWORD b[(40 + 1024 + 64) / 4]; BITMAPINFO *i = (BITMAPINFO *)b; int k, n = nc ? nc : 1 << bpp;
    memset(b, 0, sizeof b);
    i->bmiHeader.biSize = 40; i->bmiHeader.biWidth = W; i->bmiHeader.biHeight = h; i->bmiHeader.biPlanes = 1;
    i->bmiHeader.biBitCount = (WORD)bpp; i->bmiHeader.biClrUsed = nc;
    for (k = 0; bpp <= 8 && k < n; k++) {
        i->bmiColors[k].rgbRed = (BYTE)(k * 37 + 10); i->bmiColors[k].rgbGreen = (BYTE)(k * 91 + 3); i->bmiColors[k].rgbBlue = (BYTE)(k * 13 + 200);
    }
    if (bpp == 1) { memset(i->bmiColors, 0, 8); i->bmiColors[1].rgbRed = 255; i->bmiColors[1].rgbGreen = 200; }
    return i;
}
static void depth(int bpp, int nc)
{
    static BYTE buf[W * H * 4]; struct { BITMAPINFOHEADER h; RGBQUAD c[256]; DWORD guard[4]; } x;
    void *v = NULL, *v2 = NULL, *hp[40]; RGBQUAD ct[256]; BITMAP bm; RECT r; HBRUSH br; HGDIOBJ o, o2; COLORREF c;
    BYTE *p, *q; int st = (W * bpp + 31) / 32 * 4, i, n = nc ? nc : 1 << bpp;
    HDC sc = GetDC(NULL), m = p_CreateCompatibleDC(NULL), m2 = p_CreateCompatibleDC(NULL);
    HBITMAP b = p_CreateDIBSection(sc, head(H, bpp, nc), DIB_RGB_COLORS, &v, NULL, 0), b2 = p_CreateDIBSection(sc, head(H, bpp, nc), DIB_RGB_COLORS, &v2, NULL, 0);
    fprintf(out, "== %d bits, %d colours: %s\n", bpp, nc, b && b2 ? "two sections" : "NO SECTION");
    if (!b || !b2) return;
    p = (BYTE *)v; q = (BYTE *)v2;
    for (i = 0; i < 40; i++) hp[i] = HeapAlloc(GetProcessHeap(), 0, 100 + i * 8);     /* free blocks around */
    for (i = 0; i < 40; i++) HeapFree(GetProcessHeap(), 0, hp[i]);
    for (i = 0; i < st * H; i++) p[i] = (BYTE)(bpp == 8 ? i * 7 % n : i * 7);
    o = p_SelectObject(m, b); o2 = p_SelectObject(m2, b2); p_GdiFlush();
    fprintf(out, "written %08lx\n", sum(p, st * H));
    SetRect(&r, 8, 4, 40, 12); br = p_CreateSolidBrush(RGB(47, 94, 213)); p_FillRect(m, &r, br); p_GdiFlush();
    bytes("fillrect", p + st * 25 + 6 * bpp / 8, 8); p_DeleteObject(br);
    p_PatBlt(m, 48, 4, 16, 8, BLACKNESS); p_PatBlt(m, 64, 4, 16, 8, WHITENESS); p_PatBlt(m, 80, 4, 16, 8, DSTINVERT); p_GdiFlush();
    bytes("black/white/invert", p + st * 25 + 46 * bpp / 8, 10); fprintf(out, "after them %08lx\n", sum(p, st * H));
    c = p_SetPixel(m, 3, 3, RGB(84, 185, 226));
    fprintf(out, "setpixel %06lx, getpixel %06lx %06lx, number 0 %06lx\n", c, p_GetPixel(m, 3, 3), p_GetPixel(m, 4, 3), p_GetPixel(m, 50, 6));
    bytes("pixel", p + st * 28, 8);
    n = p_GetObjectA(b, sizeof bm, &bm); fprintf(out, "object %d: %ldx%ld %d %d %ld\n", n, bm.bmWidth, bm.bmHeight, bm.bmPlanes, bm.bmBitsPixel, bm.bmWidthBytes);
    n = (int)p_GetDIBColorTable(m, 0, 256, ct); fprintf(out, "table %d %08lx\n", n, sum(ct, n * 4));
    p_SelectObject(m, o); p_GdiFlush();
    memset(&x, 0xCC, sizeof x); memset(&x.h, 0, 40); x.h.biSize = 40; n = p_GetDIBits(sc, b, 0, 0, NULL, (BITMAPINFO *)&x, 0);
    fprintf(out, "query %d: %ldx%ld %d bits, compression %ld, size %ld\n", n, x.h.biWidth, x.h.biHeight, x.h.biBitCount, x.h.biCompression, x.h.biSizeImage);
    memset(&x, 0xCC, sizeof x); x.h = head(H, bpp, 0)->bmiHeader; memset(buf, 0, sizeof buf); n = p_GetDIBits(sc, b, 0, H, buf, (BITMAPINFO *)&x, 0);
    fprintf(out, "own format %d %08lx table %08lx guard %s\n", n, sum(buf, st * H), sum(x.c, 4 << bpp), x.guard[0] == 0xCCCCCCCCUL ? "whole" : "BROKEN");
    x.h = head(-H, 24, 0)->bmiHeader; n = p_GetDIBits(sc, b, 0, H, buf, (BITMAPINFO *)&x, 0);
    fprintf(out, "24 bits top-down %d %08lx\n", n, sum(buf, W * 3 * H)); bytes("its pixels", buf + W * 3 * 6 + 21, 9);
    x.h = head(H, 32, 0)->bmiHeader; memset(buf, 0, sizeof buf); n = p_GetDIBits(sc, b, 5, 7, buf, (BITMAPINFO *)&x, 0);
    fprintf(out, "32 bits, lines 5 to 11: %d %08lx\n", n, sum(buf, W * 4 * 8));
    for (i = 0; i < W * H; i++) { buf[i * 3] = (BYTE)(i * 3); buf[i * 3 + 1] = (BYTE)(i * 5); buf[i * 3 + 2] = (BYTE)i; }
    x.h = head(H, 24, 0)->bmiHeader; n = p_SetDIBits(sc, b2, 0, H, buf, (BITMAPINFO *)&x, 0); fprintf(out, "setdibits %d\n", n); bytes("lowest row", q, 12);
    n = p_SetDIBits(sc, b2, 3, 4, buf, (BITMAPINFO *)&x, 0); fprintf(out, "setdibits, lines 3 to 6: %d %08lx\n", n, sum(q, st * H));
    o = p_SelectObject(m, b); p_SelectObject(m2, b2);
    p_BitBlt(m2, 5, 5, 60, 20, m, 3, 2, SRCCOPY); p_GdiFlush(); fprintf(out, "copy %08lx\n", sum(q, st * H));
    p_BitBlt(m2, 70, 5, 60, 20, m, 3, 2, SRCAND); p_BitBlt(m2, 70, 15, 60, 16, m, 3, 2, SRCPAINT); p_BitBlt(m2, 100, 0, 40, 30, m, 3, 1, SRCINVERT);
    p_GdiFlush(); fprintf(out, "and, or, xor %08lx\n", sum(q, st * H));
    p_BitBlt(m2, 13, 3, 80, 20, m2, 5, 5, SRCCOPY); p_GdiFlush(); fprintf(out, "within itself %08lx\n", sum(q, st * H));
    for (i = 0; i < 256; i++) { ct[i].rgbRed = (BYTE)(i * 3); ct[i].rgbGreen = (BYTE)(255 - i); ct[i].rgbBlue = (BYTE)(i * 9); ct[i].rgbReserved = 0; }
    n = (int)p_SetDIBColorTable(m, 0, 1U << bpp, ct); c = p_GetPixel(m, 100, 20); fprintf(out, "new table %d, pixel %06lx\n", n, c);
    p_SelectObject(m, o); x.h = head(H, 24, 0)->bmiHeader; memset(buf, 0, sizeof buf); n = p_GetDIBits(sc, b, 0, H, buf, (BITMAPINFO *)&x, 0);
    fprintf(out, "new colours %d %08lx\n", n, sum(buf, W * 3 * H));
    p_SelectObject(m2, o2); p_DeleteObject(b); p_DeleteObject(b2); p_DeleteDC(m); p_DeleteDC(m2); ReleaseDC(NULL, sc);
}
/* the drawing calls that need no GDI, inside a stepped ring (made of rectangles: each
 * system has its own idea of an ellipse) */
static void region(int bpp)
{
    void *v = NULL, *v2 = NULL; static DWORD pic[40 * 20]; BITMAPINFO bi; BYTE *q; int st = (W * bpp + 31) / 32 * 4, i, o; RECT r; HBRUSH br; HRGN a, b0; HGDIOBJ s1, s2;
    HDC sc = GetDC(NULL), m = p_CreateCompatibleDC(NULL), m2 = p_CreateCompatibleDC(NULL);
    HBITMAP b = p_CreateDIBSection(sc, head(H, bpp, 0), DIB_RGB_COLORS, &v, NULL, 0), b2 = p_CreateDIBSection(sc, head(-H, bpp, 0), DIB_RGB_COLORS, &v2, NULL, 0);
    fprintf(out, "== %d bits in a region: %s\n", bpp, b && b2 ? "two sections" : "NO SECTION");
    if (!b || !b2) return;
    q = (BYTE *)v2; for (i = 0; i < st * H; i++) ((BYTE *)v)[i] = (BYTE)(i * 11 + 5);
    for (i = 0; i < 40 * 20; i++) pic[i] = (DWORD)i * 7919UL & 0xFFFFFFUL;
    if (bpp == 16) for (i = 0; i < st * H / 2; i++) ((WORD *)v)[i] &= 0x7FFF;
    if (bpp == 32) for (i = 0; i < W * H; i++) ((DWORD *)v)[i] &= 0xFFFFFFUL;
    a = CreateRectRgn(4, 12, 140, 20);
    for (i = 0; i < 4; i++) { b0 = CreateRectRgn(10 + i * 9, 9 - i * 3, 134 - i * 11, 23 + i * 2); CombineRgn(a, a, b0, RGN_OR); DeleteObject(b0); }
    b0 = CreateRectRgn(45, 8, 99, 21); CombineRgn(a, a, b0, RGN_DIFF); DeleteObject(b0);
    s1 = p_SelectObject(m, b); s2 = p_SelectObject(m2, b2);
    for (o = 0; o < 2; o++) {
        if (o) p_SetViewportOrgEx(m2, 9, 3, NULL);
        fprintf(out, "origin %d: region kind %d, box", o, p_SelectClipRgn(m2, a)); GetRgnBox(a, &r); fprintf(out, " %ld,%ld-%ld,%ld\n", r.left, r.top, r.right, r.bottom);
        br = p_CreateSolidBrush(bpp <= 8 ? RGB(47, 94, 213) : RGB(0x20, 0x90, 0xF8)); SetRect(&r, 0, 0, 90, 32); p_FillRect(m2, &r, br); p_DeleteObject(br); p_GdiFlush(); fprintf(out, "fill %08lx\n", sum(q, st * H));
        p_PatBlt(m2, 60, 0, 40, 32, DSTINVERT); p_GdiFlush(); fprintf(out, "invert %08lx\n", sum(q, st * H));
        p_BitBlt(m2, 20, 2, 110, 28, m, 7, 1, SRCCOPY); p_GdiFlush(); fprintf(out, "copy %08lx\n", sum(q, st * H));
        p_BitBlt(m2, 5, 5, 50, 22, m, 60, 4, SRCINVERT); p_BitBlt(m2, 70, 0, 80, 32, m, 0, 0, SRCAND); p_BitBlt(m2, 30, 10, 80, 20, m, 9, 9, SRCPAINT); p_GdiFlush(); fprintf(out, "xor, and, or %08lx\n", sum(q, st * H));
        if (bpp > 8) {
            ZeroMemory(&bi, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 40; bi.bmiHeader.biHeight = -20; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
            i = p_StretchDIBits(m2, 80, 6, 40, 20, 0, 0, 40, 20, pic, &bi, DIB_RGB_COLORS, SRCCOPY); p_GdiFlush(); fprintf(out, "stretchdibits %d %08lx\n", i, sum(q, st * H));
        }
    }
    p_SelectClipRgn(m2, NULL); p_SetViewportOrgEx(m2, 0, 0, NULL); p_BitBlt(m2, 0, 0, 20, 10, m, 0, 0, SRCCOPY); p_GdiFlush(); fprintf(out, "without a region %08lx\n", sum(q, st * H));
    p_SelectObject(m, s1); p_SelectObject(m2, s2); p_DeleteObject(b); p_DeleteObject(b2); p_DeleteDC(m); p_DeleteDC(m2); DeleteObject(a); ReleaseDC(NULL, sc);
}
int main(int argc, char **argv)
{
    static const int e[] = { 32, 24, 16, 8, 4 };
    static const int d[] = { 8, 24, 8, 0, 4, 0, 1, 0, 8, 256 }; int k;
    out = argc > 1 ? fopen(argv[1], "w") : stdout;
    if (!out) return 1;
    bindall();
    for (k = 0; k < 10; k += 2) { depth(d[k], d[k + 1]); fprintf(out, "heap %s\n", HeapValidate(GetProcessHeap(), 0, NULL) ? "whole" : "DAMAGED"); fflush(out); }
    for (k = 0; k < 5; k++) region(e[k]);
    fprintf(out, "heap %s\n", HeapValidate(GetProcessHeap(), 0, NULL) ? "whole" : "DAMAGED");
    if (argc > 1) fclose(out);
    return 0;
}
