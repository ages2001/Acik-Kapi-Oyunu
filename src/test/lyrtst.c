/* lyrtst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * A window with alpha per pixel (UpdateLayeredWindow): 12 pixels of nothing
 * around a solid square.  The window behind changes its colour while the popup
 * is open; the edge has to show the new colour, the square stays.  Run it
 * through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
typedef BOOL (WINAPI *ULW)(HWND, HDC, POINT *, SIZE *, HDC, POINT *, COLORREF, void *, DWORD);
typedef HBITMAP (WINAPI *CDS)(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
static COLORREF g_c = RGB(255, 255, 0); static int bad;
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { PAINTSTRUCT p; RECT r; HBRUSH b; if (m == WM_PAINT) { BeginPaint(h, &p); GetClientRect(h, &r); b = CreateSolidBrush(g_c); FillRect(p.hdc, &r, b); DeleteObject(b); EndPaint(h, &p); return 0; } return DefWindowProcA(h, m, w, l); }
static void pump(DWORD ms) { DWORD t = GetTickCount(); MSG m; while (GetTickCount() - t < ms) { while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); Sleep(10); } }
static void at(const char *what, int x, int y, COLORREF want) { HDC d = GetDC(NULL); COLORREF c = GetPixel(d, x, y); ReleaseDC(NULL, d); if (c != want) bad++; printf("%-34s %06lx  %s\n", what, c, c == want ? "right" : "WRONG"); fflush(stdout); }
int main(void)
{
    WNDCLASSA c; HWND a, b; HMODULE u = GetModuleHandleA("USER32.DLL"); ULW f = (ULW)GetProcAddress(u, "UpdateLayeredWindow"); CDS cd = (CDS)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "CreateDIBSection");
    BITMAPINFO bi; DWORD *p; HDC sd, d; HBITMAP bm; POINT z = { 0, 0 }, at0 = { 100, 100 }; SIZE s = { 80, 80 }; BYTE bf[4] = { 0, 0, 255, 1 }; int x, y;
    if (!f || !cd) { printf("no UpdateLayeredWindow or CreateDIBSection\n"); return 1; }
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "LyrTst"; RegisterClassA(&c);
    a = CreateWindowA("LyrTst", "", WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS, 60, 60, 200, 200, NULL, NULL, c.hInstance, NULL); SetForegroundWindow(a); pump(300);
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = 80; bi.bmiHeader.biHeight = -80; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    d = GetDC(NULL); sd = CreateCompatibleDC(d); bm = cd(d, &bi, 0, (void **)&p, NULL, 0); SelectObject(sd, bm); ReleaseDC(NULL, d);
    for (y = 0; y < 80; y++) for (x = 0; x < 80; x++) p[y * 80 + x] = x < 12 || y < 12 || x >= 68 || y >= 68 ? 0 : 0xFF0000FF;
    b = CreateWindowExA(0x80000, "LyrTst", "", WS_POPUP, 100, 100, 80, 80, a, NULL, c.hInstance, NULL);
    printf("UpdateLayeredWindow %d\n", f(b, NULL, &at0, &s, sd, &z, 0, bf, 2)); ShowWindow(b, SW_SHOWNOACTIVATE); pump(600);
    at("square", 140, 140, RGB(0, 0, 255)); at("left edge, yellow behind", 104, 140, RGB(255, 255, 0));
    g_c = RGB(0, 255, 0); InvalidateRect(a, NULL, FALSE); pump(1200);
    at("beside it, now green", 95, 140, RGB(0, 255, 0)); at("left edge", 104, 140, RGB(0, 255, 0)); at("upper edge", 140, 103, RGB(0, 255, 0)); at("right edge", 175, 140, RGB(0, 255, 0)); at("lower edge", 140, 176, RGB(0, 255, 0)); at("corner", 101, 101, RGB(0, 255, 0)); at("square", 140, 140, RGB(0, 0, 255));
    /* at the right edge of the window behind: beyond it is another colour */
    { HWND k = CreateWindowA("LyrTst", "", WS_POPUP | WS_CLIPSIBLINGS, 260, 60, 100, 200, NULL, NULL, c.hInstance, NULL); COLORREF g = g_c; HDC q; RECT r; HBRUSH br;
      ShowWindow(k, SW_SHOWNOACTIVATE); g_c = RGB(255, 0, 0); UpdateWindow(k); g_c = g; at0.x = 180; f(b, NULL, &at0, &s, sd, &z, 0, bf, 2); pump(600);
      g_c = RGB(255, 255, 0); InvalidateRect(a, NULL, FALSE); UpdateWindow(a); q = GetDC(k); GetClientRect(k, &r); br = CreateSolidBrush(RGB(0, 255, 255)); FillRect(q, &r, br); DeleteObject(br); ReleaseDC(k, q); pump(1200);
      at("beyond the edge", 262, 140, RGB(0, 255, 255)); at("last pixels before the edge", 256, 140, RGB(255, 255, 0)); at("... in the lower corner", 258, 178, RGB(255, 255, 0)); }
    /* painted behind and moved by a few pixels before anybody looked at the edge again */
    at0.x = 118; f(b, NULL, &at0, &s, sd, &z, 0, bf, 2); pump(600); g_c = RGB(255, 0, 255); InvalidateRect(a, NULL, FALSE); UpdateWindow(a); at0.x = 120; f(b, NULL, &at0, &s, sd, &z, 0, bf, 2); pump(1200);
    at("moved at once: left edge", 125, 140, RGB(255, 0, 255)); at("moved at once: right edge", 194, 140, RGB(255, 0, 255)); at("moved at once: lower edge", 160, 176, RGB(255, 0, 255));
    printf("%d wrong\n", bad); return bad;
}
