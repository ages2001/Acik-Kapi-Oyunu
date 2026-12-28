/* alftst.c - the steps a toolbar takes with the common controls' standard pictures (32 bits, alpha), counted one by one.
 * ALFTST OUT.TXT; by the Retro Driver Consortium (initial development: ages2001) */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>
static FILE *o; static DWORD *g_px;
static void pict(const char *t, HBITMAP b)
{
    BITMAPINFO i; HDC dc = CreateCompatibleDC(NULL); BITMAP bm; int k, r, a = 0, c = 0, n;
    memset(&bm, 0, sizeof bm); GetObjectA(b, sizeof bm, &bm);
    memset(&i, 0, sizeof i); i.bmiHeader.biSize = 40; i.bmiHeader.biWidth = bm.bmWidth; i.bmiHeader.biHeight = -bm.bmHeight; i.bmiHeader.biPlanes = 1; i.bmiHeader.biBitCount = 32;
    n = (int)(bm.bmWidth * bm.bmHeight); g_px = (DWORD *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n * 4 + 4096); if (!g_px) return;
    r = GetDIBits(dc, b, 0, bm.bmHeight, g_px, &i, DIB_RGB_COLORS);
    for (k = 0; k < n; k++) { if (g_px[k] >> 24) a++; if (g_px[k] & 0xFFFFFF) c++; }
    fprintf(o, "%-28s %ldx%ldx%d bits %p: GetDIBits %d, with alpha %d, not black %d, middle of the first %08lX\n", t, bm.bmWidth, bm.bmHeight, bm.bmBitsPixel, bm.bmBits, r, a, c, g_px[12 * bm.bmWidth + 12]);
    fflush(o); HeapFree(GetProcessHeap(), 0, g_px); DeleteDC(dc);
}
int main(int ac, char **av)
{
    HMODULE cc = LoadLibraryA("COMCTL32.DLL"); HBITMAP b, m, od, om, s; HDC d, dm, ds; HIMAGELIST il; IMAGEINFO ii; int k, n, w, id; COLORREF face = GetSysColor(COLOR_BTNFACE); BITMAP bm;
    typedef HIMAGELIST (WINAPI *CR)(int, int, UINT, int, int); typedef int (WINAPI *AM)(HIMAGELIST, HBITMAP, COLORREF); typedef BOOL (WINAPI *DR)(HIMAGELIST, int, HDC, int, int, UINT); typedef BOOL (WINAPI *GI)(HIMAGELIST, int, IMAGEINFO *);
    CR cr = (CR)GetProcAddress(cc, "ImageList_Create"); AM am = (AM)GetProcAddress(cc, "ImageList_AddMasked"); DR dr = (DR)GetProcAddress(cc, "ImageList_Draw"); GI gi = (GI)GetProcAddress(cc, "ImageList_GetImageInfo");
    o = fopen(ac > 1 ? av[1] : "C:\\ALF.TXT", "w"); if (!o) return 99;
    for (id = 121; id <= 131; id += 10) {
        b = (HBITMAP)LoadImageA(cc, MAKEINTRESOURCEA(id), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
        fprintf(o, "picture %d: %p\n", id, b); if (!b) continue;
        pict(" loaded", b); GetObjectA(b, sizeof bm, &bm);
        d = CreateCompatibleDC(NULL); od = (HBITMAP)SelectObject(d, b); dm = CreateCompatibleDC(NULL); m = CreateBitmap(bm.bmWidth, bm.bmHeight, 1, 1, NULL); om = (HBITMAP)SelectObject(dm, m);
        SetBkColor(d, face); BitBlt(dm, 0, 0, bm.bmWidth, bm.bmHeight, d, 0, 0, SRCCOPY);
        for (n = 0, k = 0; k < bm.bmWidth * bm.bmHeight; k++) if (GetPixel(dm, k % bm.bmWidth, k / bm.bmWidth)) n++;
        fprintf(o, " mask: %d of %ld set\n", n, (long)bm.bmWidth * bm.bmHeight);
        SetBkColor(d, RGB(255, 255, 255)); BitBlt(d, 0, 0, bm.bmWidth, bm.bmHeight, dm, 0, 0, 0x220326);
        SelectObject(d, od); SelectObject(dm, om); pict(" after NOTSRCAND", b); DeleteDC(d); DeleteDC(dm); DeleteObject(m); DeleteObject(b);
        b = (HBITMAP)LoadImageA(cc, MAKEINTRESOURCEA(id), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
        il = cr(24, 24, 0x20 | 1, 5, 2); n = am(il, b, face); fprintf(o, " AddMasked: %d, count %d\n", n, ImageList_GetImageCount(il));
        if (gi && gi(il, 0, &ii)) { pict(" list's picture", ii.hbmImage); if (ii.hbmMask) pict(" list's mask", ii.hbmMask); }
        for (k = 0; k < 3; k++) {                                  /* the call that fills the list, by itself: 1 top-down and whole, 2 bottom-up, 3 onto a list's kind of bitmap */
            BITMAPINFO i; DWORD *v = NULL, *px = (DWORD *)HeapAlloc(GetProcessHeap(), 0, bm.bmWidth * bm.bmHeight * 4); HBITMAP z; HDC zd = CreateCompatibleDC(NULL); int r, j, c = 0;
            for (j = 0; j < bm.bmWidth * bm.bmHeight; j++) px[j] = 0x80402010UL;
            memset(&i, 0, sizeof i); i.bmiHeader.biSize = 40; i.bmiHeader.biWidth = 96; i.bmiHeader.biHeight = 48; i.bmiHeader.biPlanes = 1; i.bmiHeader.biBitCount = 32;
            z = CreateDIBSection(NULL, &i, DIB_RGB_COLORS, (void **)&v, NULL, 0); SelectObject(zd, z);
            i.bmiHeader.biWidth = bm.bmWidth; i.bmiHeader.biHeight = k == 1 ? 24 : -24; i.bmiHeader.biSizeImage = bm.bmWidth * 24 * 4;
            r = StretchDIBits(zd, 24, 24, 24, 24, 24, 0, 24, 24, px, &i, DIB_RGB_COLORS, SRCCOPY); GdiFlush();
            for (j = 0; j < 96 * 48; j++) if (v && v[j] == 0x80402010UL) c++;
            fprintf(o, " StretchDIBits %d: %d, %d points right of 576 (bits %p), at 24,24 %08lX and %08lX\n", k, r, c, v, v ? v[24 * 96 + 24] : 0, v ? v[23 * 96 + 24] : 0); DeleteDC(zd); DeleteObject(z); HeapFree(GetProcessHeap(), 0, px);
        }
        ds = GetDC(NULL); d = CreateCompatibleDC(ds); s = CreateCompatibleBitmap(ds, 24, 24); od = (HBITMAP)SelectObject(d, s); PatBlt(d, 0, 0, 24, 24, WHITENESS); w = dr(il, 0, d, 0, 0, ILD_TRANSPARENT);
        for (n = 0, k = 0; k < 576; k++) if (GetPixel(d, k % 24, k / 24) != RGB(255, 255, 255)) n++;
        fprintf(o, " drawn: %d, points not white %d\n", w, n); SelectObject(d, od); DeleteDC(d); ReleaseDC(NULL, ds);
    }
    fclose(o); return 0;
}
