/*
 * alphacut.c - AlphaBlend into a small bitmap that shows only a part of the picture
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ALPHACUT [FILE]     Windows' programs paint the background of a window into the bitmap of a control, moved by the control's place
 *                       (Chrome's updater, for each step of its bar).  What comes out has to be the same points as in the whole
 *                       picture - with one opacity, with an opacity for each point, scaled, with a clip region - and quickly.  Through REXLDR.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef BOOL (WINAPI *AB)(HDC, int, int, int, int, HDC, int, int, int, int, DWORD);
#define W 160
#define H 120
static HBITMAP sect(HDC dc, int w, int h, DWORD **b, int al)
{
    BITMAPINFO bi; HBITMAP m; int x, y; memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    m = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)b, NULL, 0); if (!m) return NULL;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) { DWORD a = al ? (DWORD)((x * 5 + y) & 255) : 255, c = (DWORD)((x * 3 + y * 7) & 255); c = c * a / 255; (*b)[y * w + x] = (a << 24) | (c << 16) | ((c / 2) << 8) | (c / 3); }
    return m;
}
int main(int argc, char **argv)
{
    static const char *const t[] = { "one opacity", "an opacity for each point", "one opacity, a bitmap of the display", "one opacity, scaled", "one opacity, clip region" };
    FILE *o = argc > 1 ? fopen(argv[1], "w") : stdout; HMODULE m = LoadLibraryA("MSIMG32.DLL"); AB ab = m ? (AB)GetProcAddress(m, "AlphaBlend") : NULL; HDC scr = GetDC(NULL), s, a, b; DWORD *bits, v = GetVersion(), t0, n; int k, x, y, bad = 0;
    if (!o) return 99; fprintf(o, "Windows %d.%d, %d bits\n", LOBYTE(LOWORD(v)), HIBYTE(LOWORD(v)), GetDeviceCaps(scr, BITSPIXEL) * GetDeviceCaps(scr, PLANES)); if (!ab) { fprintf(o, "no AlphaBlend\n"); return 98; }
    s = CreateCompatibleDC(scr); a = CreateCompatibleDC(scr); b = CreateCompatibleDC(scr);
    for (k = 0; k < 5; k++) {
        HBITMAP sb = sect(scr, W, H, &bits, k == 1), so, ma = CreateCompatibleBitmap(scr, W, H), mb = CreateCompatibleBitmap(scr, 50, 30), oa, ob; DWORD bf = k == 1 ? 0x01FF0000UL : 0x004D0000UL; HRGN r = NULL; int wrong = 0, sw = k == 3 ? W / 2 : W, sh = k == 3 ? H / 2 : H; BOOL ok; RECT f; HBRUSH br = CreateSolidBrush(RGB(0, 128, 128));
        so = SelectObject(s, sb);
        if (k == 2) { HDC q = CreateCompatibleDC(scr); HBITMAP d2 = CreateCompatibleBitmap(scr, W, H), qo = SelectObject(q, d2); BitBlt(q, 0, 0, W, H, s, 0, 0, SRCCOPY); SelectObject(q, qo); DeleteDC(q); SelectObject(s, d2); DeleteObject(sb); sb = d2; }
        oa = SelectObject(a, ma); ob = SelectObject(b, mb); SetRect(&f, 0, 0, W, H); FillRect(a, &f, br); FillRect(b, &f, br);
        ab(a, 0, 0, W, H, s, 0, 0, sw, sh, bf);
        if (k == 4) { r = CreateRectRgn(5, 5, 40, 20); SelectClipRgn(b, r); }
        SetViewportOrgEx(b, -70, -45, NULL); ok = ab(b, 0, 0, W, H, s, 0, 0, sw, sh, bf); SetViewportOrgEx(b, 0, 0, NULL); SelectClipRgn(b, NULL);
        for (y = 0; y < 30; y++) for (x = 0; x < 50; x++) { int in = k != 4 || (x >= 5 && x < 40 && y >= 5 && y < 20); if (GetPixel(b, x, y) != (in ? GetPixel(a, x + 70, y + 45) : GetNearestColor(b, RGB(0, 128, 128)))) wrong++; }
        if (!ok || wrong) bad++;
        fprintf(o, "  %-38s %s, %d points of 1500 differ  %s\n", t[k], ok ? "done" : "refused", wrong, !ok || wrong ? "WRONG" : "right");
        SelectObject(s, so); SelectObject(a, oa); SelectObject(b, ob); DeleteObject(sb); DeleteObject(ma); DeleteObject(mb); if (r) DeleteObject(r); DeleteObject(br);
    }
    {   /* Chrome's updater */
        HBITMAP sb = sect(scr, 650, 354, &bits, 0), so = SelectObject(s, sb), mb = CreateCompatibleBitmap(scr, 560, 30), ob = SelectObject(b, mb); SetViewportOrgEx(b, -40, -180, NULL);
        t0 = GetTickCount(); for (n = 0; n < 1000 && GetTickCount() - t0 < 5000; n++) ab(b, 0, 0, 650, 354, s, 0, 0, 650, 354, 0x004D0000UL); t0 = GetTickCount() - t0;
        fprintf(o, "  650 x 354 seen through 560 x 30: %lu.%02lu ms each\n", t0 / n, t0 * 100 / n % 100); SelectObject(b, ob); SelectObject(s, so); DeleteObject(mb); DeleteObject(sb);
    }
    fprintf(o, "%d wrong\n", bad); if (o != stdout) fclose(o); return bad;
}
