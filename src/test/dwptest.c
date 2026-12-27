/*
 * dwptest.c - two entries of DeferWindowPos for the same window (MFC shows and sizes a control bar that way)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   DWPTEST > FILE     what a child window hears when it is shown and made narrower in one go
 */
#include <windows.h>
#include <stdio.h>

static int g_on, g_size, g_changed;
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (g_on && (m == WM_WINDOWPOSCHANGING || m == WM_WINDOWPOSCHANGED)) {
        WINDOWPOS *p = (WINDOWPOS *)b;
        printf("  %s %d,%d %dx%d flags %04X\n", m == WM_WINDOWPOSCHANGED ? "WM_WINDOWPOSCHANGED " : "WM_WINDOWPOSCHANGING", p->x, p->y, p->cx, p->cy, p->flags);
        if (m == WM_WINDOWPOSCHANGED) g_changed++;
    }
    if (g_on && m == WM_SIZE) { g_size++; printf("  WM_SIZE %dx%d\n", LOWORD(b), HIWORD(b)); }
    if (g_on && m == WM_NCCALCSIZE) printf("  WM_NCCALCSIZE\n");
    if (g_on && m == WM_SHOWWINDOW) printf("  WM_SHOWWINDOW %d\n", (int)a);
    return DefWindowProcA(w, m, a, b);
}
static void round_(HWND p, HWND c, const char *what, int order)
{
    HDWP d; RECT r;
    SetWindowPos(c, NULL, 0, 0, 300, 20, SWP_NOZORDER | SWP_NOACTIVATE | SWP_HIDEWINDOW);
    printf("%s\n", what); g_on = 1; g_size = g_changed = 0;
    d = BeginDeferWindowPos(8);
    if (order == 0 || order == 2) d = DeferWindowPos(d, c, NULL, 0, 0, 0, 0, SWP_SHOWWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    if (order != 2) d = DeferWindowPos(d, c, NULL, 0, 0, 120, 20, SWP_NOZORDER | SWP_NOACTIVATE);
    if (order == 1) d = DeferWindowPos(d, c, NULL, 0, 0, 0, 0, SWP_SHOWWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    if (order == 3) d = DeferWindowPos(d, c, NULL, 0, 0, 140, 20, SWP_NOZORDER | SWP_NOACTIVATE);
    EndDeferWindowPos(d); g_on = 0; GetClientRect(c, &r);
    printf("  -> %ldx%ld, visible %d, WM_WINDOWPOSCHANGED %d, WM_SIZE %d%s\n", r.right, r.bottom, (GetWindowLongA(c, GWL_STYLE) & WS_VISIBLE) != 0, g_changed, g_size, order != 2 && !g_size ? "   *** NO WM_SIZE" : "");
    (void)p;
}
int main(void)
{
    WNDCLASSA wc; HWND p, c; DWORD v = GetVersion();
    ZeroMemory(&wc, sizeof wc); wc.lpfnWndProc = wp; wc.hInstance = GetModuleHandleA(NULL); wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.lpszClassName = "DWPTEST"; RegisterClassA(&wc);
    printf("Windows %u.%02u%s\n", LOBYTE(LOWORD(v)), HIBYTE(LOWORD(v)), v & 0x80000000UL ? "" : " NT");
    p = CreateWindowA("DWPTEST", "DWPTEST", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 340, 200, NULL, NULL, wc.hInstance, NULL);
    c = CreateWindowA("DWPTEST", "", WS_CHILD, 0, 0, 300, 20, p, NULL, wc.hInstance, NULL);
    round_(p, c, "shown, then sized", 0); round_(p, c, "sized, then shown", 1); round_(p, c, "only shown", 2); round_(p, c, "sized twice", 3);
    DestroyWindow(p);
    return 0;
}
