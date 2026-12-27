/*
 * rdwtest.c - guest probe: what RedrawWindow leaves to be painted
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   RDWTEST            one line a case; the same lines on every Windows
 *
 * Office 2007 invalidates the line that changed with RedrawWindow(region) and
 * asks GetUpdateRgn at once what it has to draw.
 */
#include <windows.h>
#include <stdio.h>
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
static void pump(void) { MSG g; while (PeekMessageA(&g, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&g); }
int main(void)
{
    static const UINT fl[] = { 0x01, 0x21, 0x81, 0xA1, 0x41, 0x61, 0x05, 0x85, 0x401, 0x101, 0x1A1, 0x03, 0xA3 };
    static const UINT op[] = { 0x08, 0x88, 0x28 };
    WNDCLASSA c; HWND p, w; HRGN g, u, e; RECT r, b, k; int i, t, how, child, busy, n = 0;
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = GetModuleHandleA(NULL); c.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); c.lpszClassName = "RDWP"; RegisterClassA(&c);
    p = CreateWindowA("RDWP", "p", WS_POPUP | WS_CLIPCHILDREN | WS_VISIBLE, 20, 20, 400, 300, NULL, NULL, NULL, NULL);
    w = CreateWindowA("RDWP", "c", WS_CHILD | WS_VISIBLE, 10, 10, 330, 270, p, NULL, NULL, NULL);
    g = CreateRectRgn(0, 0, 1, 1); u = CreateRectRgn(0, 0, 1, 1); e = CreateRectRgn(0, 0, 0, 0);
    for (child = 0; child < 2; child++) for (busy = 0; busy < 2; busy++) for (how = 0; how < 4; how++) for (i = 0; i < 13; i++) {
        HWND h = child ? w : p; BOOL ok;
        pump(); UpdateWindow(p); UpdateWindow(w); pump(); ValidateRect(p, NULL); ValidateRect(w, NULL);
        if (busy) { SetRect(&r, 5, 5, 15, 15); InvalidateRect(h, &r, FALSE); }
        SetRectRgn(g, 0, 95, 330, 130); SetRect(&r, 0, 95, 330, 130); SetRectRgn(u, 0, 0, 1, 1); SetRect(&b, -1, -1, -1, -1); SetRect(&k, -1, -1, -1, -1);
        ok = how == 0 ? RedrawWindow(h, NULL, g, fl[i]) : how == 1 ? RedrawWindow(h, &r, NULL, fl[i]) : how == 2 ? RedrawWindow(h, NULL, NULL, fl[i]) : RedrawWindow(h, NULL, e, fl[i]);
        t = GetUpdateRgn(h, u, FALSE); GetRgnBox(u, &b); GetUpdateRect(h, &k, FALSE);
        printf("%3d %s%s %s %04x: %d | region %d %ld,%ld-%ld,%ld | rect %ld,%ld-%ld,%ld\n", ++n, child ? "child" : "top", busy ? " (part invalid)" : "", how == 0 ? "region" : how == 1 ? "rect" : how == 2 ? "all" : "empty region", fl[i], ok, t, b.left, b.top, b.right, b.bottom, k.left, k.top, k.right, k.bottom);
    }
    for (i = 0; i < 3; i++) {
        pump(); InvalidateRect(w, NULL, FALSE); SetRectRgn(g, 0, 95, 330, 130); RedrawWindow(w, NULL, g, op[i]); SetRectRgn(u, 0, 0, 1, 1);
        t = GetUpdateRgn(w, u, FALSE); GetRgnBox(u, &b); printf("%3d validate %04x: region %d %ld,%ld-%ld,%ld, %d bytes\n", ++n, op[i], t, b.left, b.top, b.right, b.bottom, (int)GetRegionData(u, 0, NULL));
    }
    return 0;
}
