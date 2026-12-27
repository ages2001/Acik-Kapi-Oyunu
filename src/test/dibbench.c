/* dibbench.c - how the host's GDI treats the "double negative height" blit of
 * a top-down DIB (cairo's upload_box), and how long each way of putting a
 * 32-bpp frame on the screen takes.  Writes C:\REXT\DIBBENCH.TXT.
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test) */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define W 640
#define H 404           /* DIB height */
#define Y 4             /* box: rows Y .. Y+BH-1 */
#define BH 400
static FILE *f; static HWND g_w; static DWORD *g_td, *g_bu; static unsigned short *g_16; static unsigned char *g_24;
static struct { BITMAPINFOHEADER h; DWORD m[3]; } bi;
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
static DWORD rowcol(int t) { return ((DWORD)((t & 7) * 32 + 16) << 16) | ((DWORD)(((t >> 3) & 7) * 32 + 16) << 8) | (DWORD)(((t >> 6) & 7) * 32 + 16); }
static int rowof(COLORREF c) { if (c == CLR_INVALID) return -2; return (GetRValue(c) >> 5) | ((GetGValue(c) >> 5) << 3) | ((GetBValue(c) >> 5) << 6); }
static void hdr(int bpp, int h) { memset(&bi, 0, sizeof bi); bi.h.biSize = sizeof bi.h; bi.h.biWidth = W; bi.h.biHeight = h; bi.h.biPlanes = 1; bi.h.biBitCount = (WORD)bpp; bi.h.biCompression = BI_RGB; }
static void clear(HDC dc) { RECT r; SetRect(&r, 0, 0, W, H + 8); FillRect(dc, &r, (HBRUSH)GetStockObject(WHITE_BRUSH)); }
static void probe(HDC dc, const char *what, int rc)
{
    fprintf(f, "%-46s rc=%d rows at y=3,4,5,203,403,404: %d %d %d %d %d %d\r\n", what, rc,
            rowof(GetPixel(dc, 10, 3)), rowof(GetPixel(dc, 10, 4)), rowof(GetPixel(dc, 10, 5)),
            rowof(GetPixel(dc, 10, 203)), rowof(GetPixel(dc, 10, 403)), rowof(GetPixel(dc, 10, 404)));
    fflush(f);
}
#define TIME(what, call) { DWORD t0, t1; int i, rc = 0; clear(dc); GetPixel(dc, 0, 0); t0 = GetTickCount(); \
    for (i = 0; i < 20; i++) { rc = call; GetPixel(dc, 0, 0); } t1 = GetTickCount(); \
    fprintf(f, "%-46s %4lu ms per frame\r\n", what, (t1 - t0) / 20); probe(dc, "", rc); }
int WINAPI WinMain(HINSTANCE hi, HINSTANCE hp, LPSTR cl, int sh)
{
    WNDCLASSA wc; HDC dc, mdc; HBITMAP bm; int x, t, bpp; MSG m; DWORD rm = 0, gm = 0, bmk = 0;
    (void)hp; (void)cl; (void)sh;
    f = fopen("C:\\REXT\\DIBBENCH.TXT", "wb"); if (!f) return 1;
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = wp; wc.hInstance = hi; wc.lpszClassName = "RexDibBench";
    wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); RegisterClassA(&wc);
    g_w = CreateWindowExA(0, "RexDibBench", "", WS_POPUP, 0, 0, W, H + 8, NULL, NULL, hi, NULL);
    ShowWindow(g_w, SW_SHOW); UpdateWindow(g_w);
    while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
    dc = GetDC(g_w); bpp = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES);
    fprintf(f, "GetVersion=%08lx display %dx%d %d bpp; value = source row (top-down) found at that screen row, -1.. = none\r\n",
            GetVersion(), GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), bpp);
    g_td = (DWORD *)malloc(W * H * 4); g_bu = (DWORD *)malloc(W * BH * 4);
    g_16 = (unsigned short *)malloc(W * BH * 2); g_24 = (unsigned char *)malloc(W * BH * 3);
    for (t = 0; t < H; t++) for (x = 0; x < W; x++) g_td[t * W + x] = rowcol(t);
    /* 1. cairo's call, unchanged */
    hdr(32, -H);
    TIME("1 StretchDIBits top-down, both heights < 0", StretchDIBits(dc, 0, Y + BH - 1, W, -BH, 0, H - (Y - 1), W, -BH, g_td, (BITMAPINFO *)&bi, DIB_RGB_COLORS, SRCCOPY))
    /* 2. the same rows as a bottom-up DIB of their own, nothing mirrored */
    for (t = 0; t < BH; t++) memcpy(g_bu + (BH - 1 - t) * W, g_td + (Y + t) * W, W * 4);
    hdr(32, BH);
    TIME("2 StretchDIBits bottom-up copy, 1:1", StretchDIBits(dc, 0, Y, W, BH, 0, 0, W, BH, g_bu, (BITMAPINFO *)&bi, DIB_RGB_COLORS, SRCCOPY))
    TIME("3 SetDIBitsToDevice bottom-up copy 32 bpp", SetDIBitsToDevice(dc, 0, Y, W, BH, 0, 0, 0, BH, g_bu, (BITMAPINFO *)&bi, DIB_RGB_COLORS))
    /* 4. 24 bpp */
    for (t = 0; t < BH; t++) for (x = 0; x < W; x++) { DWORD c = g_bu[t * W + x]; unsigned char *p = g_24 + (t * W + x) * 3; p[0] = (unsigned char)c; p[1] = (unsigned char)(c >> 8); p[2] = (unsigned char)(c >> 16); }
    hdr(24, BH);
    TIME("4 SetDIBitsToDevice bottom-up copy 24 bpp", SetDIBitsToDevice(dc, 0, Y, W, BH, 0, 0, 0, BH, g_24, (BITMAPINFO *)&bi, DIB_RGB_COLORS))
    /* 5. the display's own 16-bit format */
    if (bpp == 16 || bpp == 15) {
        struct { BITMAPINFOHEADER h; DWORD m[256]; } q; HBITMAP cb = CreateCompatibleBitmap(dc, 1, 1);
        memset(&q, 0, sizeof q); q.h.biSize = sizeof q.h;
        GetDIBits(dc, cb, 0, 0, NULL, (BITMAPINFO *)&q, DIB_RGB_COLORS);
        GetDIBits(dc, cb, 0, 0, NULL, (BITMAPINFO *)&q, DIB_RGB_COLORS);
        DeleteObject(cb);
        fprintf(f, "display format query: bitcount=%d compression=%lu masks %08lx %08lx %08lx\r\n", q.h.biBitCount, q.h.biCompression, q.m[0], q.m[1], q.m[2]);
        rm = q.m[0]; gm = q.m[1]; bmk = q.m[2];
        if (q.h.biCompression != BI_BITFIELDS || !rm) { rm = 0x7c00; gm = 0x03e0; bmk = 0x001f; }
        { int g6 = (gm == 0x07e0);
          DWORD t0 = GetTickCount(); int k;
          for (k = 0; k < 20; k++)
              for (t = 0; t < BH; t++) for (x = 0; x < W; x++) { DWORD c = g_bu[t * W + x];
                  g_16[t * W + x] = g6 ? (unsigned short)(((c >> 8) & 0xf800) | ((c >> 5) & 0x07e0) | ((c >> 3) & 0x1f))
                                       : (unsigned short)(((c >> 9) & 0x7c00) | ((c >> 6) & 0x03e0) | ((c >> 3) & 0x1f)); }
          fprintf(f, "user-mode 32->16 conversion                    %4lu ms per frame\r\n", (GetTickCount() - t0) / 20); }
        hdr(16, BH); bi.h.biCompression = BI_BITFIELDS; bi.m[0] = rm; bi.m[1] = gm; bi.m[2] = bmk;
        TIME("5 SetDIBitsToDevice 16 bpp BI_BITFIELDS", SetDIBitsToDevice(dc, 0, Y, W, BH, 0, 0, 0, BH, g_16, (BITMAPINFO *)&bi, DIB_RGB_COLORS))
        bi.h.biSizeImage = W * BH * 2;
        TIME("5b same with biSizeImage set", SetDIBitsToDevice(dc, 0, Y, W, BH, 0, 0, 0, BH, g_16, (BITMAPINFO *)&bi, DIB_RGB_COLORS))
        TIME("5c StretchDIBits 16 bpp BI_BITFIELDS", StretchDIBits(dc, 0, Y, W, BH, 0, 0, W, BH, g_16, (BITMAPINFO *)&bi, DIB_RGB_COLORS, SRCCOPY))
        {   /* 8. raw device-format bits into a device bitmap, then BitBlt */
            HDC m8 = CreateCompatibleDC(dc); HBITMAP b8 = CreateCompatibleBitmap(dc, W, BH); BITMAP bmi8; unsigned short *td16 = (unsigned short *)malloc(W * BH * 2);
            int g6 = (gm == 0x07e0); HBITMAP old8;
            GetObjectA(b8, sizeof bmi8, &bmi8);
            fprintf(f, "device bitmap: %ldx%ld planes=%d bits=%d widthbytes=%ld\r\n", bmi8.bmWidth, bmi8.bmHeight, bmi8.bmPlanes, bmi8.bmBitsPixel, bmi8.bmWidthBytes);
            old8 = (HBITMAP)SelectObject(m8, b8);
#define CONV8 for (t = 0; t < BH; t++) for (x = 0; x < W; x++) { DWORD c = g_td[(Y + t) * W + x]; \
                td16[t * W + x] = g6 ? (unsigned short)(((c >> 8) & 0xf800) | ((c >> 5) & 0x07e0) | ((c >> 3) & 0x1f)) \
                                     : (unsigned short)(((c >> 9) & 0x7c00) | ((c >> 6) & 0x03e0) | ((c >> 3) & 0x1f)); }
            CONV8
            TIME("8 convert + SetBitmapBits + BitBlt", (SelectObject(m8, old8), SetBitmapBits(b8, W * BH * 2, td16), SelectObject(m8, b8), BitBlt(dc, 0, Y, W, BH, m8, 0, 0, SRCCOPY)))
            { DWORD t0 = GetTickCount(); int k; for (k = 0; k < 20; k++) { CONV8 SelectObject(m8, old8); SetBitmapBits(b8, W * BH * 2, td16); SelectObject(m8, b8); BitBlt(dc, 0, Y, W, BH, m8, 0, 0, SRCCOPY); GetPixel(dc, 0, 0); }
              fprintf(f, "8 with the conversion included                 %4lu ms per frame\r\n", (GetTickCount() - t0) / 20); }
            { DWORD t0 = GetTickCount(); int k; LONG n = 0; for (k = 0; k < 20; k++) { SelectObject(m8, old8); n = GetBitmapBits(b8, W * BH * 2, td16); SelectObject(m8, b8); }
              fprintf(f, "GetBitmapBits of the device bitmap             %4lu ms per frame (returned %ld)\r\n", (GetTickCount() - t0) / 20, n); }
            { DWORD t0 = GetTickCount(); int k; hdr(32, BH); for (k = 0; k < 20; k++) GetDIBits(dc, b8, 0, BH, g_bu, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
              fprintf(f, "GetDIBits 32 bpp from the device bitmap        %4lu ms per frame\r\n", (GetTickCount() - t0) / 20); }
        }
        if (rm == 0x7c00) { hdr(16, BH);
            TIME("6 SetDIBitsToDevice 16 bpp BI_RGB (555)", SetDIBitsToDevice(dc, 0, Y, W, BH, 0, 0, 0, BH, g_16, (BITMAPINFO *)&bi, DIB_RGB_COLORS)) }
    }
    /* 7. reference: a device bitmap */
    mdc = CreateCompatibleDC(dc); bm = CreateCompatibleBitmap(dc, W, BH); SelectObject(mdc, bm);
    hdr(32, BH); SetDIBits(dc, bm, 0, BH, g_bu, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
    TIME("7 BitBlt from a device bitmap (reference)", BitBlt(dc, 0, Y, W, BH, mdc, 0, 0, SRCCOPY))
    { DWORD t0 = GetTickCount(); int k; for (k = 0; k < 20; k++) SetDIBits(dc, bm, 0, BH, g_bu, (BITMAPINFO *)&bi, DIB_RGB_COLORS);
      fprintf(f, "SetDIBits 32 bpp into the device bitmap        %4lu ms per frame\r\n", (GetTickCount() - t0) / 20); }
    {   /* 9. the same calls through REXSHIM */
        typedef int (WINAPI *PS)(HDC, int, int, int, int, int, int, int, int, const void *, const BITMAPINFO *, UINT, DWORD);
        typedef int (WINAPI *PD)(HDC, int, int, DWORD, DWORD, int, int, UINT, UINT, const void *, const BITMAPINFO *, UINT);
        typedef HBITMAP (WINAPI *PC)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
        HMODULE sh = LoadLibraryA("D:\\REXSHIM.DLL");
        PS ss = sh ? (PS)GetProcAddress(sh, "StretchDIBits") : NULL; PD sd = sh ? (PD)GetProcAddress(sh, "SetDIBitsToDevice") : NULL;
        PC cds = sh ? (PC)GetProcAddress(sh, "CreateDIBSection") : NULL;
        fprintf(f, "REXSHIM %p StretchDIBits %p SetDIBitsToDevice %p\r\n", (void *)sh, (void *)ss, (void *)sd);
        if (ss && sd) {
            hdr(32, -H);
            TIME("9a REXSHIM StretchDIBits, cairo's call", ss(dc, 0, Y + BH - 1, W, -BH, 0, H - (Y - 1), W, -BH, g_td, (BITMAPINFO *)&bi, DIB_RGB_COLORS, SRCCOPY))
            hdr(32, BH);
            TIME("9b REXSHIM StretchDIBits bottom-up 1:1", ss(dc, 0, Y, W, BH, 0, 0, W, BH, g_bu, (BITMAPINFO *)&bi, DIB_RGB_COLORS, SRCCOPY))
            TIME("9c REXSHIM SetDIBitsToDevice bottom-up", sd(dc, 0, Y, W, BH, 0, 0, 0, BH, g_bu, (BITMAPINFO *)&bi, DIB_RGB_COLORS))
            /* a partial rectangle of the bottom-up image: rows 100..199 (top-down) to y = 104 */
            clear(dc);
            { int rc = ss(dc, 0, Y + 100, W, 100, 0, BH - 200, W, 100, g_bu, (BITMAPINFO *)&bi, DIB_RGB_COLORS, SRCCOPY);
              fprintf(f, "9d partial: rc=%d rows at y=103,104,203,204: %d %d %d %d (want none 104 203 none)\r\n", rc,
                      rowof(GetPixel(dc, 10, 103)), rowof(GetPixel(dc, 10, 104)), rowof(GetPixel(dc, 10, 203)), rowof(GetPixel(dc, 10, 204))); }
        }
        { HBITMAP b32 = CreateBitmap(64, 64, 1, 32, NULL); HDC m2 = CreateCompatibleDC(dc); HGDIOBJ o = b32 ? SelectObject(m2, b32) : NULL;
          fprintf(f, "32-bit CreateBitmap %p selectable into a memory DC: %s\r\n", (void *)b32, o ? "yes" : "no");
          if (o) SelectObject(m2, o); if (b32) DeleteObject(b32); DeleteDC(m2); }
        if (cds) {
            void *pb = NULL; HBITMAP ds; hdr(32, -BH); ds = cds(dc, (BITMAPINFO *)&bi, DIB_RGB_COLORS, &pb, NULL, 0);
            fprintf(f, "REXSHIM CreateDIBSection %p bits %p\r\n", (void *)ds, pb);
        }
    }
    fprintf(f, "done\r\n"); fclose(f);
    ReleaseDC(g_w, dc);
    return 0;
}
