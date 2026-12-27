/*
 * rgtest.c - RetroExtender guest probe: windows cut to a shape (SetWindowRgn; shimapi28.c)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *     RGTEST.EXE OUT [REXSHIM.DLL]
 */
#include "rxt.h"
#define F(ret, name, args) typedef ret (WINAPI *P##name) args; P##name name = (P##name)t_fn(#name)
#define RED RGB(255, 0, 0)
#define BLUE RGB(0, 0, 255)
#define GREEN RGB(0, 255, 0)
static COLORREF g_c[3] = { BLUE, RED, GREEN }; static int g_clicks;
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    int k = (int)GetWindowLongA(h, 0); RECT r;
    if (m == WM_ERASEBKGND) { HBRUSH b = CreateSolidBrush(g_c[k]); GetClientRect(h, &r); FillRect((HDC)w, &r, b); DeleteObject(b); return 1; }
    if (m == WM_LBUTTONDOWN) g_clicks += k == 0 ? 1 : 100;
    return DefWindowProcA(h, m, w, l);
}
static void pump(DWORD ms) { DWORD t = GetTickCount(); MSG m; do { while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); } Sleep(5); } while (GetTickCount() - t < ms); }
static COLORREF at(int x, int y) { HDC d = GetDC(NULL); COLORREF c = GetPixel(d, x, y); ReleaseDC(NULL, d); return c; }
static HWND win(int k, HWND par, DWORD style, int x, int y, int w, int h) { HWND n = CreateWindowExA(0, "RGTESTW", k ? "shape" : "behind", style, x, y, w, h, par, NULL, GetModuleHandleA(NULL), NULL); SetWindowLongA(n, 0, k); return n; }
int main(int argc, char **argv)
{
    WNDCLASSA c; HWND a, b, d; HRGN r, q; int k; RECT box; POINT p;
    if (t_begin(argc, argv)) return 2;
    {
        F(int, SetWindowRgn, (HWND, HRGN, BOOL)); F(int, GetWindowRgn, (HWND, HRGN)); F(int, GetWindowRgnBox, (HWND, LPRECT));
        if (t_missing) return t_end("RGTEST");
        memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.cbWndExtra = 4; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "RGTESTW"; c.hCursor = LoadCursorA(NULL, IDC_ARROW); RegisterClassA(&c);
        a = win(0, NULL, WS_POPUP, 20, 20, 500, 380); ShowWindow(a, SW_SHOW); UpdateWindow(a); pump(200);
        /* a shape set before the window is shown */
        b = win(1, a, WS_POPUP, 60, 60, 200, 100); q = CreateRectRgn(0, 0, 1, 1); k = GetWindowRgn(b, q); OK2(k == ERROR, "no shape yet: %d", k);
        r = CreateEllipticRgn(0, 0, 200, 100); k = SetWindowRgn(b, r, TRUE); OK2(k, "an ellipse: %lu", GetLastError()); k = GetWindowRgn(b, q); OK3(k == COMPLEXREGION && EqualRgn(q, r), "asked back: %d %d", k, EqualRgn(q, r));
        k = GetWindowRgnBox(b, &box); OK4(k == COMPLEXREGION && box.right > 190 && box.right <= 200 && box.bottom > 90, "its box: %d, %ld %ld", k, box.right, box.bottom);
        ShowWindow(b, SW_SHOWNOACTIVATE); UpdateWindow(b); pump(300);
        OK2(at(160, 110) == RED, "the middle: %lx", at(160, 110)); OK2(at(62, 62) == BLUE, "a corner: %lx", at(62, 62)); OK2(at(257, 157) == BLUE, "the corner opposite: %lx", at(257, 157));
        /* the mouse */
        p.x = 160; p.y = 110; OK2(WindowFromPoint(p) == b, "the window under the middle: %p", WindowFromPoint(p)); k = (int)SendMessageA(b, WM_NCHITTEST, 0, MAKELONG(62, 62)); OK2(k == HTTRANSPARENT, "hit beside it: %d", k); k = (int)SendMessageA(b, WM_NCHITTEST, 0, MAKELONG(160, 110)); OK2(k == HTCLIENT, "hit on it: %d", k);
        /* moved */
        SetWindowPos(b, NULL, 180, 200, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); pump(300); OK2(at(280, 250) == RED, "moved, the middle: %lx", at(280, 250)); OK2(at(182, 202) == BLUE, "a corner there: %lx", at(182, 202)); OK2(at(160, 110) == BLUE, "where it was: %lx", at(160, 110));
        /* painted again, another shape, none */
        InvalidateRect(b, NULL, TRUE); pump(200); OK2(at(182, 202) == BLUE, "painted again: %lx", at(182, 202));
        SetWindowRgn(b, CreateRectRgn(0, 0, 100, 100), TRUE); pump(300); OK3(at(230, 250) == RED && at(330, 250) == BLUE, "its left half: %lx %lx", at(230, 250), at(330, 250));
        SetWindowRgn(b, NULL, TRUE); pump(300); OK3(at(182, 202) == RED && at(330, 250) == RED, "a rectangle again: %lx %lx", at(182, 202), at(330, 250)); OK2(GetWindowRgn(b, q) == ERROR, "no shape: %d", 0);
        /* a shape for a window that is there already */
        SetWindowRgn(b, CreateEllipticRgn(0, 0, 200, 100), TRUE); pump(500); OK3(at(182, 202) == BLUE && at(280, 250) == RED, "cut while it is seen: %lx %lx", at(182, 202), at(280, 250));
        /* a child */
        d = win(2, a, WS_CHILD, 300, 40, 80, 80); SetWindowRgn(d, CreateEllipticRgn(0, 0, 80, 80), FALSE); ShowWindow(d, SW_SHOW); pump(300); OK3(at(20 + 340, 20 + 80) == GREEN && at(20 + 302, 20 + 42) == BLUE, "a round child: %lx, its corner %lx", at(360, 100), at(322, 62));
        if (GetEnvironmentVariableA("RGWAIT", (char *)&box, 8)) pump(20000);
        DestroyWindow(b); DestroyWindow(a); DeleteObject(q);
    }
    return t_end("RGTEST");
}
