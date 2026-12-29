/*
 * sectblt.c - a 32-bit DIB section onto the screen: right, and how fast?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   SECTBLT [FILE]     sections of both kinds (from the top down, from the bottom up) with four squares of plain colours; BitBlt of all of it, of a
 *                      part, with moved origins, half outside a clip region; points of the screen are read back.  Then 612 x 447 points again
 *                      and again: Google Chrome draws its window like that for each step of its waiting wheel.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef HBITMAP (WINAPI *CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
#define S 32
static const DWORD C[4] = { 0xFF0000, 0x00FF00, 0x0000FF, 0xFFFFFF }; static FILE *o; static int bad;
static HBITMAP sect(CDS mk, HDC dc, int w, int h, int up, DWORD **b)
{ BITMAPINFO bi; memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = up ? h : -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; return mk(dc, &bi, DIB_RGB_COLORS, (void **)b, NULL, 0); }
static COLORREF ref(DWORD c) { return RGB((c >> 16) & 255, (c >> 8) & 255, c & 255); }
static void look(HDC dc, const char *what, int x, int y, int sx, int sy, int w, int h, const RECT *clip, COLORREF back)       /* the picture's point sx,sy is at x,y */
{
    int i, j, no = 0, n = 0; for (j = 4; j < h; j += 8) for (i = 4; i < w; i += 8) {
        COLORREF g = GetPixel(dc, x + i, y + j), e = ref(C[((sy + j) / S) * 2 + (sx + i) / S]); POINT p; p.x = x + i; p.y = y + j; if (clip && !PtInRect(clip, p)) e = back; n++; if (g != e) no++; }
    if (no) bad++; fprintf(o, "  %-34s %d of %d points differ  %s\n", what, no, n, no ? "WRONG" : "right"); fflush(o);
}
int main(int argc, char **argv)
{
    DWORD v = GetVersion(), *b, t, n; HWND h; WNDCLASSA c; MSG q; HDC dc, m; CDS mk = (CDS)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "CreateDIBSection"); int up, i; RECT all, cl; HBRUSH gr = GetStockObject(LTGRAY_BRUSH); COLORREF back; HRGN r;
    o = argc > 1 ? fopen(argv[1], "w") : stdout; if (!o) return 99; if (!mk) { fprintf(o, "no CreateDIBSection\n"); fclose(o); return 98; }
    memset(&c, 0, sizeof c); c.lpfnWndProc = DefWindowProcA; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "RexSectBlt"; c.hbrBackground = gr; RegisterClassA(&c);
    h = CreateWindowExA(WS_EX_TOPMOST, "RexSectBlt", "", WS_POPUP | WS_VISIBLE, 10, 10, 620, 460, NULL, NULL, c.hInstance, NULL); while (PeekMessageA(&q, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&q);
    dc = GetDC(h); m = CreateCompatibleDC(dc); GetClientRect(h, &all); fprintf(o, "Windows %d.%d, %d colour bits\n", LOBYTE(LOWORD(v)), HIBYTE(LOWORD(v)), GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES));
    for (up = 0; up < 2; up++) {
        HBITMAP s = sect(mk, dc, 2 * S, 2 * S, up, &b), was; int x, y; if (!s) { fprintf(o, "no section\n"); bad++; continue; } was = SelectObject(m, s);
        for (y = 0; y < 2 * S; y++) for (x = 0; x < 2 * S; x++) b[(up ? 2 * S - 1 - y : y) * 2 * S + x] = 0xFF000000UL | C[(y / S) * 2 + x / S];
        fprintf(o, "%s\n", up ? "from the bottom up" : "from the top down"); FillRect(dc, &all, gr); back = GetPixel(dc, 300, 300);
        BitBlt(dc, 20, 30, 2 * S, 2 * S, m, 0, 0, SRCCOPY); look(dc, "all of it", 20, 30, 0, 0, 2 * S, 2 * S, NULL, 0);
        BitBlt(dc, 120, 30, 40, 48, m, 24, 8, SRCCOPY); look(dc, "a part", 120, 30, 24, 8, 40, 48, NULL, 0);
        SetViewportOrgEx(m, -8, -16, NULL); SetViewportOrgEx(dc, 200, 30, NULL); BitBlt(dc, 3, 5, 40, 40, m, 8, 24, SRCCOPY); SetViewportOrgEx(m, 0, 0, NULL); SetViewportOrgEx(dc, 0, 0, NULL); look(dc, "with moved origins", 203, 35, 0, 8, 40, 40, NULL, 0);
        SetRect(&cl, 310, 40, 340, 70); r = CreateRectRgnIndirect(&cl); SelectClipRgn(dc, r); BitBlt(dc, 300, 30, 2 * S, 2 * S, m, 0, 0, SRCCOPY); SelectClipRgn(dc, NULL); DeleteObject(r); look(dc, "in a clip region", 300, 30, 0, 0, 2 * S, 2 * S, &cl, back);
        x = b[5]; SetPixel(m, 1, 1, 0x123456); GdiFlush(); if ((DWORD)x != b[5]) bad++;
        SelectObject(m, was); DeleteObject(s);
    }
    for (up = 0; up < 2; up++) {
        HBITMAP s = sect(mk, dc, 612, 447, 0, &b), was = SelectObject(m, s); if (!s) break;
        /* noise and white, half each; or what a window is: white, a grey line, some black on a tenth of the rows */
        for (i = 0; i < 612 * 447; i++) { int x = i % 612, y = i / 612; b[i] = 0xFF000000UL | (up ? (y == 140 ? 0xC4C7C5UL : (y % 40) < 4 && x < 400 && (x * 7 + y * 3) % 5 < 2 ? 0x1F1F1FUL : 0xFFFFFFUL) : x < 300 ? 0xFFFFFFUL : (DWORD)(i * 37) & 0xF8F8F8UL); }
        t = GetTickCount(); for (n = 0; n < 200 && GetTickCount() - t < 10000; n++) { b[612 * 20 + 40 + n % 8] ^= 0x808080UL; BitBlt(dc, 0, 0, 612, 447, m, 0, 0, SRCCOPY); } GdiFlush(); t = GetTickCount() - t;
        fprintf(o, "612 x 447, %s: %lu ms each (%lu times)\n", up ? "a window" : "half noise", t / n, n); fflush(o); SelectObject(m, was); DeleteObject(s);
    }
    ReleaseDC(h, dc); DeleteDC(m); DestroyWindow(h); fprintf(o, "%d wrong\n", bad); if (o != stdout) fclose(o); return bad;
}
