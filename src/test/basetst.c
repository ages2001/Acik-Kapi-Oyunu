/* basetst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * A window that takes its title bar into the client area, does not erase and
 * does not paint yet (Chrome, Electron) shows the colour of its class, not
 * what was on the screen; one that paints keeps what it painted; so does an
 * ordinary window that draws in WM_ERASEBKGND.  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
static int own, paint, bad, erase;
static COLORREF at(int x, int y);
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    PAINTSTRUCT p; HBRUSH b;
    if (m == WM_NCCALCSIZE && own) return 0;
    if (m == WM_ERASEBKGND) { if (erase) { RECT r; GetClientRect(h, &r); r.right /= 2; b = CreateSolidBrush(RGB(0, 255, 0)); FillRect((HDC)w, &r, b); DeleteObject(b); } return 1; }
    if (m == WM_PAINT) { BeginPaint(h, &p); if (paint) { b = CreateSolidBrush(RGB(255, 0, 0)); FillRect(p.hdc, &p.rcPaint, b); DeleteObject(b); } EndPaint(h, &p); return 0; }
    return DefWindowProcA(h, m, w, l);
}
static COLORREF at(int x, int y) { HDC d = GetDC(NULL); COLORREF c; GdiFlush(); c = GetPixel(d, x, y); ReleaseDC(NULL, d); return c; }
static void is(const char *t, COLORREF c, COLORREF want) { int ok = c == want; if (!ok) bad++; printf("  %-60s %06lx  %s\n", t, c, ok ? "right" : "WRONG"); }
static void pump(void) { MSG m; while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); }
static HWND make(const char *cls) { return CreateWindowA(cls, "basetst", WS_OVERLAPPEDWINDOW, 100, 100, 300, 200, NULL, NULL, GetModuleHandleA(NULL), NULL); }
int main(void)
{
    WNDCLASSA c; HWND under, h; memset(&c, 0, sizeof c); c.lpfnWndProc = proc; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "RexBaseBlue"; c.hbrBackground = CreateSolidBrush(RGB(0, 0, 255)); RegisterClassA(&c);
    c.lpszClassName = "RexBaseNone"; c.hbrBackground = NULL; RegisterClassA(&c); c.lpfnWndProc = DefWindowProcA; c.lpszClassName = "RexBaseYel"; c.hbrBackground = CreateSolidBrush(RGB(255, 255, 0)); RegisterClassA(&c);
    under = CreateWindowExA(WS_EX_TOPMOST, "RexBaseYel", "", WS_POPUP | WS_VISIBLE, 50, 50, 400, 300, NULL, NULL, c.hInstance, NULL); UpdateWindow(under); pump(); is("what lies below: yellow", at(250, 200), RGB(255, 255, 0));
    own = 1; paint = 0; h = make("RexBaseBlue"); SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); ShowWindow(h, SW_SHOW); pump();
    is("own title bar, not painted: the colour of the class", at(250, 200), RGB(0, 0, 255)); is("... where the title bar would be", at(250, 110), RGB(0, 0, 255)); DestroyWindow(h); pump();
    h = make("RexBaseNone"); SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW); pump(); is("a class without a brush: the window colour", at(250, 200), GetSysColor(COLOR_WINDOW)); DestroyWindow(h); pump();
    own = 0; h = make("RexBaseBlue"); SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); ShowWindow(h, SW_SHOW); own = 1; SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED); pump();
    is("title bar taken in later: the colour of the class there", at(250, 110), RGB(0, 0, 255)); DestroyWindow(h); pump();
    own = 0; paint = 2; h = make("RexBaseBlue"); SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); ShowWindow(h, SW_SHOW); UpdateWindow(h); is("a window that paints: its red", at(250, 200), RGB(255, 0, 0)); own = 1; SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED); pump();
    is("... after its frame has changed: still there", at(250, 200), RGB(255, 0, 0)); is("... and red in the room of the title bar", at(250, 110), RGB(255, 0, 0)); DestroyWindow(h); pump();
    own = 0; paint = 0; h = make("RexBaseBlue"); SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW); is("an ordinary window that does not erase: its class's colour", at(250, 200), RGB(0, 0, 255)); pump(); is("... later", at(250, 200), RGB(0, 0, 255)); DestroyWindow(h); pump();
    erase = 1; h = make("RexBaseBlue"); SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); ShowWindow(h, SW_SHOW); pump(); is("one that draws in WM_ERASEBKGND: its green", at(150, 200), RGB(0, 255, 0)); is("... beside it the colour of the class", at(350, 200), RGB(0, 0, 255));
    ShowWindow(h, SW_HIDE); pump(); UpdateWindow(under); erase = 0; ShowWindow(h, SW_SHOW); pump(); is("shown again, no erase: not filled a second time", at(350, 200), RGB(255, 255, 0)); DestroyWindow(h); pump();
    h = make("RexBaseNone"); SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); ShowWindow(h, SW_SHOW); pump(); is("no brush: the window colour", at(250, 200), GetSysColor(COLOR_WINDOW)); DestroyWindow(h);
    printf("%d wrong\n", bad); return bad;
}
