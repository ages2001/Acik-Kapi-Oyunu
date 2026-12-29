/* rgnown.c - who owns a region after SetWindowRgn: the program deletes its handle right after (as MFC's CRgn does) and the
 * window must still be painted, inside its shape and nowhere else.  Prints to the file named as argument.  GPL-2.0 */
#include <windows.h>
#include <stdio.h>
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_PAINT) { PAINTSTRUCT p; RECT r; HBRUSH b = CreateSolidBrush(RGB(255, 0, 0)); HDC d = BeginPaint(h, &p); GetClientRect(h, &r); FillRect(d, &r, b); EndPaint(h, &p); DeleteObject(b); return 0; }
    if (m == WM_ERASEBKGND) return 1;
    return DefWindowProcA(h, m, w, l);
}
static void run(int ms) { MSG m; DWORD t = GetTickCount(); while (GetTickCount() - t < (DWORD)ms) { if (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&m); else Sleep(10); } }
int main(int c, char **a)
{
    WNDCLASSA k; HWND h; int i; typedef int (WINAPI *P)(HWND, HRGN, BOOL); P f = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "SetWindowRgn");
    if (c > 1) freopen(a[1], "w", stdout);
    if (!f) { printf("no SetWindowRgn\n"); return 1; }
    ZeroMemory(&k, sizeof k); k.lpfnWndProc = wp; k.hInstance = GetModuleHandleA(NULL); k.lpszClassName = "rgnown"; RegisterClassA(&k);
    for (i = 0; i < 3; i++) {
        HRGN g; int r, d; HDC s; COLORREF p1, p2;
        h = CreateWindowExA(WS_EX_TOPMOST, "rgnown", "t", WS_POPUP, 100, 100, 200, 200, NULL, NULL, k.hInstance, NULL);
        g = CreateRectRgn(0, 0, i == 1 ? 100 : 200, 200);
        if (i < 2) { r = f(h, g, TRUE); d = DeleteObject(g); ShowWindow(h, SW_SHOW); }
        else { ShowWindow(h, SW_SHOW); UpdateWindow(h); r = f(h, g, TRUE); d = DeleteObject(g); }
        UpdateWindow(h); run(700); InvalidateRect(h, NULL, TRUE); run(500);
        s = GetDC(NULL); p1 = GetPixel(s, 150, 200); p2 = GetPixel(s, 250, 200); ReleaseDC(NULL, s);
        printf("%s: set %d, program's delete %d, left half %06lX (0000FF), right half %s\n", i == 0 ? "whole window" : i == 1 ? "left half" : "whole window, shown before", r, d, p1, p2 == 0xFF ? "painted" : "not painted");
        fflush(stdout); DestroyWindow(h); run(200);
    }
    return 0;
}
