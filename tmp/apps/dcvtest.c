/*
 * dcvtest.c - guest probe: a DC kept from before its window was moved or shown
 * by ages2001
 *
 *   DCVTEST            one line a case: what arrived on the screen
 *
 * Office 2007 asks for the DC of its document window once and keeps it.  Each
 * case makes a window, takes a DC, changes the window, draws a red bitmap
 * through the kept DC and looks at the screen with another one.
 */
#include <windows.h>
#include <stdio.h>
static HDC m; static HBITMAP b;
static LRESULT CALLBACK wp(HWND h, UINT g, WPARAM w, LPARAM l) { return DefWindowProcA(h, g, w, l); }
static void pump(void) { MSG g; while (PeekMessageA(&g, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&g); }
static int seen(HWND w, int x, int y) { POINT p; HDC s = GetDC(NULL); COLORREF c; p.x = x; p.y = y; ClientToScreen(w, &p); c = GetPixel(s, p.x, p.y); ReleaseDC(NULL, s); return c == RGB(255, 0, 0); }
static void one(const char *what, int own, int child, int mode, int help)
{
    HWND p, w; HDC d; RECT r; int a, c;
    p = CreateWindowA("DCVP", "p", WS_POPUP | WS_CLIPCHILDREN | (mode & 8 ? 0 : WS_VISIBLE), 20, 20, 300, 200, NULL, NULL, NULL, NULL);
    w = child ? CreateWindowA(own ? "DCVO" : "DCVC", "c", WS_CHILD | (mode & 1 ? 0 : WS_VISIBLE), 0, 0, mode & 2 ? 0 : 200, mode & 2 ? 0 : 100, p, NULL, NULL, NULL) : p;
    pump(); d = GetDC(w);
    if (mode & 16) { GetClipBox(d, &r); }
    if (mode & 2) SetWindowPos(w, NULL, 0, 0, 200, 100, SWP_NOZORDER | SWP_NOACTIVATE);
    if (mode & 4) SetWindowPos(w, NULL, 30, 30, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    if (mode & 1) ShowWindow(w, SW_SHOWNA);
    if (mode & 8) ShowWindow(p, SW_SHOWNA);
    pump(); UpdateWindow(p); pump();
    if (help == 1) GetClipBox(d, &r);
    if (help == 2) GdiFlush();
    if (help == 3) { POINT q; GetDCOrgEx(d, &q); }
    if (help == 4) GetPixel(d, 0, 0);
    BitBlt(d, 10, 10, 20, 20, m, 0, 0, SRCCOPY); GdiFlush(); a = seen(w, 15, 15);
    BitBlt(d, 40, 10, 20, 20, m, 0, 0, SRCCOPY); GdiFlush(); c = seen(w, 45, 15);
    GetClipBox(d, &r);
    printf("%-40s own %d help %d: first %s, second %s, box %ld,%ld-%ld,%ld\n", what, own, help, a ? "seen" : "NOT SEEN", c ? "seen" : "NOT SEEN", r.left, r.top, r.right, r.bottom);
    ReleaseDC(w, d); DestroyWindow(p); pump();
}
int main(void)
{
    WNDCLASSA c; HDC s = GetDC(NULL); RECT r; HBRUSH h = CreateSolidBrush(RGB(255, 0, 0)); int own, help;
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = GetModuleHandleA(NULL); c.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
    c.lpszClassName = "DCVP"; RegisterClassA(&c); c.lpszClassName = "DCVC"; RegisterClassA(&c); c.lpszClassName = "DCVO"; c.style = CS_OWNDC; RegisterClassA(&c);
    m = CreateCompatibleDC(s); b = CreateCompatibleBitmap(s, 20, 20); SelectObject(m, b); SetRect(&r, 0, 0, 20, 20); FillRect(m, &r, h); ReleaseDC(NULL, s);
    for (own = 0; own < 2; own++) for (help = 0; help < 5; help++) {
        one("nothing changed", own, 1, 0, help); one("child shown later", own, 1, 1, help); one("child gets its size later", own, 1, 2, help); one("child moved", own, 1, 4, help);
        one("parent shown later", own, 1, 8, help); one("child: size, place, shown", own, 1, 7, help); one("parent shown, child size", own, 1, 10, help); one("the same, box asked before", own, 1, 26, help);
    }
    return 0;
}
