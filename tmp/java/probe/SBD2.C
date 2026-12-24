/* SBD: how NT draws disabled scroll bars of a window.  by ages2001 */
#include <windows.h>
#include <stdio.h>
static int g; static HBRUSH hb;
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_DESTROY && !--g) PostQuitMessage(0);
    if (m == WM_CTLCOLORSCROLLBAR) { char t[80]; HDC d = GetDC(w); int k = GetWindowLong(w, GWL_USERDATA); sprintf(t, "CTLCOLOR %d", ++hb ? k : 0); TextOut(d, 2, 2 + 14 * (b == (LPARAM)w), t, lstrlen(t)); ReleaseDC(w, d); if (k == 2) return (LRESULT)GetStockObject(NULL_BRUSH); if (k == 3) return 0; }
    return DefWindowProc(w, m, a, b);
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE p, LPSTR cl, int n)
{
    WNDCLASS c; MSG m; int i; HWND w;
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = hi; c.lpszClassName = "SBD"; c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); c.hCursor = LoadCursor(0, IDC_ARROW); RegisterClass(&c); c.lpszClassName = "SBD1"; c.hbrBackground = GetStockObject(NULL_BRUSH); RegisterClass(&c); c.lpszClassName = "SBD2"; c.hbrBackground = 0; RegisterClass(&c); c.lpszClassName = "SBD3"; c.hbrBackground = GetStockObject(LTGRAY_BRUSH); RegisterClass(&c);
    for (i = 0; i < 4; i++) {
        static const char *t[] = { "class white", "class NULL_BRUSH", "class 0", "class grey" };
        { static const char *k[] = { "SBD", "SBD1", "SBD2", "SBD3" }; w = CreateWindow(k[i], t[i], WS_OVERLAPPEDWINDOW | WS_VSCROLL | WS_HSCROLL, 10 + (i & 1) * 230, 10 + (i / 2) * 170, 220, 160, 0, 0, hi, 0); } g++;
         SetScrollRange(w, SB_VERT, 0, 100, FALSE); SetScrollRange(w, SB_HORZ, 0, 100, FALSE);
        ShowWindow(w, SW_SHOW); EnableScrollBar(w, SB_BOTH, ESB_DISABLE_BOTH); UpdateWindow(w);
    }
    while (GetMessage(&m, 0, 0, 0)) { TranslateMessage(&m); DispatchMessage(&m); }
    return 0;
}
