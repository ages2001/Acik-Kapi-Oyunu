/*
 * rgntst.c - GetRandomRgn(SYSRGN): from which corner the region of a window's DC counts
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * NT: the screen's; 95, 98, ME: the DC's (with RetroExtender: the screen's too).
 * RGNTST FILE writes what it finds.
 */
#include <windows.h>
#include <stdio.h>
typedef int (WINAPI *GRR)(HDC, HRGN, INT);
static GRR grr; static FILE *out;
static void say(HWND w, HDC dc, const char *n)
{
    HRGN r = CreateRectRgn(0, 0, 0, 0); RECT a, c; POINT p = { 0, 0 }, o = { 0, 0 }; int v; RECT b;
    v = grr(dc, r, 4); GetRgnBox(r, &a); GetClientRect(w, &c); ClientToScreen(w, &p); GetDCOrgEx(dc, &o); GetClipBox(dc, &b);
    fprintf(out, "%s: %d box (%ld,%ld)-(%ld,%ld), clip box (%ld,%ld)-(%ld,%ld), client %ldx%ld at %ld,%ld, DC origin %ld,%ld\n", n, v, a.left, a.top, a.right, a.bottom, b.left, b.top, b.right, b.bottom, c.right, c.bottom, p.x, p.y, o.x, o.y);
    DeleteObject(r);
}
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM l)
{ if (m == WM_PAINT) { PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps); say(w, dc, GetParent(w) ? "child WM_PAINT" : "WM_PAINT"); EndPaint(w, &ps); return 0; } return DefWindowProcA(w, m, a, l); }
int WINAPI WinMain(HINSTANCE i, HINSTANCE p, LPSTR c, int s)
{
    WNDCLASSA k = { 0 }; HWND w, d; HDC dc; RECT r = { 10, 20, 50, 60 }; HRGN g;
    out = fopen(c && *c ? c : "RGNTST.TXT", "w"); grr = (GRR)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "GetRandomRgn"); if (!grr) { fprintf(out, "none\n"); return 1; }
    k.lpfnWndProc = wp; k.hInstance = i; k.lpszClassName = "rgn"; k.hbrBackground = (HBRUSH)6; k.hCursor = LoadCursor(NULL, IDC_ARROW); RegisterClassA(&k);
    w = CreateWindowA("rgn", "rgn", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 90, 300, 250, NULL, NULL, i, NULL);
    d = CreateWindowA("rgn", "c", WS_CHILD | WS_VISIBLE, 60, 70, 100, 80, w, NULL, i, NULL); UpdateWindow(w); UpdateWindow(d);
    InvalidateRect(w, &r, TRUE); UpdateWindow(w); InvalidateRect(d, &r, TRUE); UpdateWindow(d);
    dc = GetDC(w); say(w, dc, "GetDC"); g = CreateRectRgn(5, 5, 25, 25); SelectClipRgn(dc, g); say(w, dc, "GetDC clipped"); ReleaseDC(w, dc);
    dc = GetDC(d); say(d, dc, "child GetDC"); ReleaseDC(d, dc); dc = GetWindowDC(w); say(w, dc, "GetWindowDC"); ReleaseDC(w, dc);
    dc = CreateCompatibleDC(NULL); say(w, dc, "memory DC"); DeleteDC(dc); fclose(out); return 0;
}
