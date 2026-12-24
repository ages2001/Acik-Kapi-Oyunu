#include <windows.h>
#include <stdio.h>
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
static void pump(void) { MSG g; while (PeekMessageA(&g, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&g); }
static HWND w; static HRGN u;
static void show(const char *what, HRGN g, int ok)
{
    RECT b, a; int t; SetRect(&b,-1,-1,-1,-1);
    t = GetUpdateRgn(w, u, FALSE); GetRgnBox(u, &b); GetRgnBox(g, &a);
    printf("%-44s %d: region %d %ld,%ld-%ld,%ld   program's %ld,%ld-%ld,%ld\n", what, ok, t, b.left, b.top, b.right, b.bottom, a.left, a.top, a.right, a.bottom);
    ValidateRect(w, NULL); pump();
}
int main(void)
{
    WNDCLASSA c; HWND p; HRGN g, e; int i, k;
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = GetModuleHandleA(NULL); c.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); c.lpszClassName = "RDWP"; RegisterClassA(&c);
    p = CreateWindowA("RDWP", "p", WS_POPUP | WS_CLIPCHILDREN | WS_VISIBLE, 20, 20, 400, 300, NULL, NULL, NULL, NULL);
    w = CreateWindowA("RDWP", "c", WS_CHILD | WS_VISIBLE, 10, 10, 330, 270, p, NULL, NULL, NULL); u = CreateRectRgn(0, 0, 1, 1);
    pump(); UpdateWindow(p); UpdateWindow(w); pump(); ValidateRect(p, NULL); ValidateRect(w, NULL);
    for (k = 0; k < 3; k++) {
        static const char *const n[] = { "RedrawWindow", "InvalidateRgn", "ValidateRgn" };
#define DO(g) (k == 0 ? RedrawWindow(w, NULL, g, 0xA1) : k == 1 ? InvalidateRgn(w, g, FALSE) : (InvalidateRect(w, NULL, FALSE), ValidateRgn(w, g)))
        char t[80];
        g = CreateRectRgn(0, 95, 330, 130);
        for (i = 0; i < 3; i++) { sprintf(t, "%s: made so, time %d", n[k], i + 1); show(t, g, DO(g)); }
        SetRectRgn(g, 0, 50, 330, 60); sprintf(t, "%s: SetRectRgn", n[k]); show(t, g, DO(g));
        SetRectRgn(g, 0, 55, 330, 65); GdiFlush(); sprintf(t, "%s: SetRectRgn, GdiFlush", n[k]); show(t, g, DO(g));
        DeleteObject(g); g = CreateRectRgn(0, 0, 1, 1); SetRectRgn(g, 0, 70, 330, 80); sprintf(t, "%s: new, SetRectRgn", n[k]); show(t, g, DO(g));
        DeleteObject(g); g = CreateRectRgn(0, 0, 1, 1); e = CreateRectRgn(0, 75, 330, 85); CombineRgn(g, e, NULL, RGN_COPY); sprintf(t, "%s: new, CombineRgn copy", n[k]); show(t, g, DO(g));
        SetRectRgn(e, 0, 80, 330, 90); CombineRgn(g, e, NULL, RGN_COPY); sprintf(t, "%s: CombineRgn copy again", n[k]); show(t, g, DO(g));
        SetRectRgn(e, 5, 5, 10, 10); CombineRgn(g, g, e, RGN_OR); sprintf(t, "%s: CombineRgn or", n[k]); show(t, g, DO(g));
        OffsetRgn(g, 3, 3); sprintf(t, "%s: OffsetRgn", n[k]); show(t, g, DO(g));
        DeleteObject(g); DeleteObject(e);
    }
    return 0;
}
