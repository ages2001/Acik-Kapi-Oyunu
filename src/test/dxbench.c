/* dxbench.c - what the display of this host can do for a program that puts
 * whole frames on the screen (REXDX): format, palette, layout of the raw bits
 * of a compatible bitmap, and the time of each way of sending a 640x480 frame.
 *     DXBENCH.EXE OUT.TXT
 * by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test) */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define W 640
#define H 480
static FILE *f; static HWND g_w; static HDC dc; static BYTE *g_b; static DWORD g_pc[256];
static struct { BITMAPINFOHEADER h; DWORD m[256]; } bi;
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
static void hdr(int bpp, int h, int n) { memset(&bi, 0, sizeof bi); bi.h.biSize = sizeof bi.h; bi.h.biWidth = W; bi.h.biHeight = h; bi.h.biPlanes = 1; bi.h.biBitCount = (WORD)bpp; bi.h.biClrUsed = n; memcpy(bi.m, g_pc, n * 4); }
static void fill(int k) { DWORD i, *p = (DWORD *)g_b; for (i = 0; i < W * H; i++) p[i] = (i * 0x01030507UL) ^ (k * 0x11111111UL); }
#define TIME(what, call) { DWORD t0, t1; int i, rc = 0; fill(1); GdiFlush(); GetPixel(dc, 0, 0); t0 = GetTickCount(); \
    for (i = 0; i < 20; i++) { rc = (int)(call); GdiFlush(); GetPixel(dc, 0, 0); } t1 = GetTickCount(); \
    fprintf(f, "%-52s %4lu.%lu ms per frame, rc=%d err=%lu\r\n", what, (t1 - t0) / 20, (t1 - t0) % 20 / 2, rc, GetLastError()); fflush(f); }
static int viabits(HDC mdc, HBITMAP bm, DWORD cb) { int r = (int)SetBitmapBits(bm, cb, g_b); BitBlt(dc, 0, 0, W, H, mdc, 0, 0, SRCCOPY); return r; }
static int bands(HDC mdc, HBITMAP bm, DWORD row, int n) { int y, r = 0; for (y = 0; y < H; y += n) { r = (int)SetBitmapBits(bm, row * n, g_b + row * y); BitBlt(dc, 0, y, W, n, mdc, 0, 0, SRCCOPY); } return r; }
static int sdbbands(int bpp, DWORD row, int n) { int y, r = 0; hdr(bpp, n, 1 << bpp); for (y = 0; y < H; y += n) r = SetDIBitsToDevice(dc, 0, y, W, n, 0, 0, 0, n, g_b + row * y, (BITMAPINFO *)&bi, DIB_RGB_COLORS); return r; }
int main(int ac, char **av)
{
    WNDCLASSA wc; HDC mdc; HBITMAP bm; BITMAP b; int bpp, i, rc; MSG m; PALETTEENTRY pe[256]; BYTE raw[64];
    f = fopen(ac > 1 ? av[1] : "DXBENCH.TXT", "wb"); if (!f) return 1;
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = wp; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "RexDxBench";
    RegisterClassA(&wc);
    g_w = CreateWindowExA(0, "RexDxBench", "", WS_POPUP, 0, 0, W, H, NULL, NULL, wc.hInstance, NULL);
    ShowWindow(g_w, SW_SHOW); UpdateWindow(g_w); SetForegroundWindow(g_w);
    while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
    dc = GetDC(g_w); bpp = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES);
    g_b = (BYTE *)malloc(W * H * 4);
    fprintf(f, "GetVersion=%08lx display %dx%d, planes %d bits %d, RASTERCAPS %04x, SIZEPALETTE %d, NUMRESERVED %d, NUMCOLORS %d, COLORRES %d\r\n", GetVersion(),
            GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), GetDeviceCaps(dc, PLANES), GetDeviceCaps(dc, BITSPIXEL), GetDeviceCaps(dc, RASTERCAPS),
            GetDeviceCaps(dc, SIZEPALETTE), GetDeviceCaps(dc, NUMRESERVED), GetDeviceCaps(dc, NUMCOLORS), GetDeviceCaps(dc, COLORRES));
    mdc = CreateCompatibleDC(dc); bm = CreateCompatibleBitmap(dc, W, H); SelectObject(mdc, bm);
    GetObjectA(bm, sizeof b, &b);
    fprintf(f, "compatible bitmap: %ldx%ld, WidthBytes %ld, planes %d, bits %d\r\n", (long)b.bmWidth, (long)b.bmHeight, (long)b.bmWidthBytes, b.bmPlanes, b.bmBitsPixel);
    for (i = 0; i < 256; i++) g_pc[i] = 0x010101UL * i;
    if (bpp <= 8) {
        rc = (int)GetSystemPaletteEntries(dc, 0, 256, pe); fprintf(f, "GetSystemPaletteEntries rc=%d", rc);
        for (i = 0; i < rc; i++) fprintf(f, "%s%02x%02x%02x", i % 16 ? " " : "\r\n  ", pe[i].peRed, pe[i].peGreen, pe[i].peBlue);
        fprintf(f, "\r\n");
        /* raw values of the pure colours: 16 pixels set one by one, then read raw */
        for (i = 0; i < 16; i++) {
            static const COLORREF v[16] = { 0, 0x000080, 0x008000, 0x008080, 0x800000, 0x800080, 0x808000, 0x808080, 0xC0C0C0, 0x0000FF, 0x00FF00, 0x00FFFF, 0xFF0000, 0xFF00FF, 0xFFFF00, 0xFFFFFF };
            SetPixel(mdc, i, 0, v[i]); g_pc[i] = ((v[i] & 0xFF) << 16) | (v[i] & 0xFF00) | (v[i] >> 16);
        }
        GdiFlush(); memset(raw, 0xEE, sizeof raw); rc = (int)GetBitmapBits(bm, sizeof raw, raw);
        fprintf(f, "raw bits of the 16 VGA colours (GetBitmapBits rc=%d):", rc); for (i = 0; i < 24; i++) fprintf(f, " %02x", raw[i]); fprintf(f, "\r\n");
    }
    if (bpp == 4) {
        hdr(4, H, 16);
        TIME("SetDIBitsToDevice 4 bpp, driver's 16 colours", SetDIBitsToDevice(dc, 0, 0, W, H, 0, 0, 0, H, g_b, (BITMAPINFO *)&bi, DIB_RGB_COLORS))
        TIME("StretchDIBits 4 bpp", StretchDIBits(dc, 0, 0, W, H, 0, 0, W, H, g_b, (BITMAPINFO *)&bi, DIB_RGB_COLORS, SRCCOPY))
        TIME("SetDIBits into a bitmap 4 bpp + BitBlt", (SetDIBits(mdc, bm, 0, H, g_b, (BITMAPINFO *)&bi, DIB_RGB_COLORS), BitBlt(dc, 0, 0, W, H, mdc, 0, 0, SRCCOPY)))
        TIME("SetBitmapBits raw + BitBlt", viabits(mdc, bm, b.bmWidthBytes * H))
        TIME("SetBitmapBits only", SetBitmapBits(bm, b.bmWidthBytes * H, g_b))
        TIME("BitBlt only", BitBlt(dc, 0, 0, W, H, mdc, 0, 0, SRCCOPY))
        TIME("SetBitmapBits raw + BitBlt, bands of 32 rows", bands(mdc, bm, b.bmWidthBytes, 32))
        TIME("SetDIBitsToDevice 4 bpp, bands of 32 rows", sdbbands(4, W / 2, 32))
        hdr(1, H, 2);
        TIME("SetDIBitsToDevice 1 bpp", SetDIBitsToDevice(dc, 0, 0, W, H, 0, 0, 0, H, g_b, (BITMAPINFO *)&bi, DIB_RGB_COLORS))
    } else {
        TIME("SetBitmapBits raw + BitBlt", viabits(mdc, bm, b.bmWidthBytes * H))
        TIME("SetBitmapBits only", SetBitmapBits(bm, b.bmWidthBytes * H, g_b))
        TIME("BitBlt only", BitBlt(dc, 0, 0, W, H, mdc, 0, 0, SRCCOPY))
        TIME("SetBitmapBits raw + BitBlt, bands of 32 rows", bands(mdc, bm, b.bmWidthBytes, 32))
    }
    hdr(8, H, 256);
    TIME("SetDIBitsToDevice 8 bpp, grey table", SetDIBitsToDevice(dc, 0, 0, W, H, 0, 0, 0, H, g_b, (BITMAPINFO *)&bi, DIB_RGB_COLORS))
    if (GetDeviceCaps(dc, RASTERCAPS) & RC_PALETTE) {
        struct { WORD v, n; PALETTEENTRY e[256]; } lp; HPALETTE hp; WORD *w = (WORD *)bi.m; int use;
        lp.v = 0x300; lp.n = 236;
        for (i = 0; i < 236; i++) { lp.e[i].peRed = (BYTE)(i % 6 * 51); lp.e[i].peGreen = (BYTE)(i / 6 % 6 * 51); lp.e[i].peBlue = (BYTE)(i / 36 % 6 * 51); if (i >= 216) lp.e[i].peRed = lp.e[i].peGreen = lp.e[i].peBlue = (BYTE)((i - 215) * 12); lp.e[i].peFlags = PC_NOCOLLAPSE; }
        hp = CreatePalette((LOGPALETTE *)&lp); SelectPalette(dc, hp, FALSE); rc = (int)RealizePalette(dc);
        fprintf(f, "RealizePalette of 236 colours: %d\r\n", rc);
        rc = (int)GetSystemPaletteEntries(dc, 0, 256, pe);
        for (i = 0; i < rc; i++) fprintf(f, "%s%02x%02x%02x", i % 16 ? " " : "\r\n  ", pe[i].peRed, pe[i].peGreen, pe[i].peBlue);
        fprintf(f, "\r\n");
        for (i = 0; i < 256; i++) w[i] = (WORD)i;
        TIME("SetDIBitsToDevice 8 bpp DIB_PAL_COLORS", SetDIBitsToDevice(dc, 0, 0, W, H, 0, 0, 0, H, g_b, (BITMAPINFO *)&bi, DIB_PAL_COLORS))
        use = (int)SetSystemPaletteUse(dc, SYSPAL_NOSTATIC); UnrealizeObject(hp); rc = (int)RealizePalette(dc);
        fprintf(f, "SYSPAL_NOSTATIC: was %d, now %u, RealizePalette %d\r\n", use, (unsigned)GetSystemPaletteUse(dc), rc);
        SetSystemPaletteUse(dc, SYSPAL_STATIC); UnrealizeObject(hp); RealizePalette(dc);
        SelectPalette(mdc, hp, FALSE); RealizePalette(mdc);
        for (i = 0; i < 12; i++) SetPixel(mdc, i, 0, PALETTEINDEX(i));
        GdiFlush(); GetBitmapBits(bm, 12, raw); fprintf(f, "raw bits of PALETTEINDEX(0..11):"); for (i = 0; i < 12; i++) fprintf(f, " %02x", raw[i]); fprintf(f, "\r\n");
    }
    hdr(24, H, 0);
    TIME("SetDIBitsToDevice 24 bpp", SetDIBitsToDevice(dc, 0, 0, W, H, 0, 0, 0, H, g_b, (BITMAPINFO *)&bi, DIB_RGB_COLORS))
    hdr(32, H, 0);
    TIME("SetDIBitsToDevice 32 bpp", SetDIBitsToDevice(dc, 0, 0, W, H, 0, 0, 0, H, g_b, (BITMAPINFO *)&bi, DIB_RGB_COLORS))
    TIME("StretchDIBits 32 bpp to half size", StretchDIBits(dc, 0, 0, W / 2, H / 2, 0, 0, W, H, g_b, (BITMAPINFO *)&bi, DIB_RGB_COLORS, SRCCOPY))
    fclose(f);
    return 0;
}
