/*
 * trsib.c - guest probe: a transparent label over a picture, both children of one window
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   TRSIB LOG
 *
 * As in Windows Installer's dialogs: the label is made first (it lies above),
 * gets WS_EX_TRANSPARENT afterwards and answers WM_CTLCOLORSTATIC with a hollow
 * brush; the picture comes second.  The log has the order of the painting and
 * the colour beside the text: the picture's (0000FF), not the window's.
 */
#include <windows.h>
#include <stdio.h>
static FILE *f; static WNDPROC os; static HWND top, lab, pic; static int bounce;
static void rg(const char *w, HWND h) { RECT r; GetUpdateRect(h, &r, FALSE); fprintf(f, "  %s update %ld %ld %ld %ld\n", w, r.left, r.top, r.right, r.bottom); }
static LRESULT CALLBACK lp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_PAINT) rg("label WM_PAINT", h);
    if (m == WM_ERASEBKGND) fprintf(f, "  label WM_ERASEBKGND\n");
    if (m == WM_CTLCOLORSTATIC) { SetBkMode((HDC)w, TRANSPARENT); return (LRESULT)GetStockObject(NULL_BRUSH); }
    return CallWindowProc(os, h, m, w, l);
}
static LRESULT CALLBACK pp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_PAINT) { PAINTSTRUCT p; HDC d; RECT r; HBRUSH b = CreateSolidBrush(RGB(255, 0, 0)); rg("picture WM_PAINT", h); d = BeginPaint(h, &p); GetClientRect(h, &r); FillRect(d, &r, b); EndPaint(h, &p); DeleteObject(b); return 0; }
    if (m == WM_ERASEBKGND) return 1;
    return DefWindowProc(h, m, w, l);
}
static LRESULT CALLBACK tp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_PAINT) rg("window WM_PAINT", h);
    if (m == WM_ERASEBKGND) fprintf(f, "  window WM_ERASEBKGND\n");
    if (m == WM_CTLCOLORSTATIC && bounce && (HWND)l == lab) return SendMessageW((HWND)l, m, w, l);
    if (m == WM_CTLCOLORSTATIC) { SetBkMode((HDC)w, TRANSPARENT); return (LRESULT)GetStockObject(NULL_BRUSH); }
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProc(h, m, w, l);
}
static void pump(int ms) { MSG m; DWORD t = GetTickCount(); while (GetTickCount() - t < (DWORD)ms) { while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessage(&m); Sleep(10); } }
static void look(const char *w) { HDC d = GetDC(top); fprintf(f, "%s: beside the text %06lX, free part of the picture %06lX, window %06lX\n", w, GetPixel(d, 180, 60), GetPixel(d, 20, 20), GetPixel(d, 280, 180)); ReleaseDC(top, d); fflush(f); }
int main(int c, char **v)
{
    WNDCLASS k; RECT r; HINSTANCE hi = GetModuleHandle(NULL); int style; DWORD st;
    f = fopen(v[1], "w"); memset(&k, 0, sizeof k); k.hInstance = hi; k.hCursor = LoadCursor(NULL, IDC_ARROW);
    k.lpfnWndProc = tp; k.hbrBackground = GetStockObject(LTGRAY_BRUSH); k.lpszClassName = "TrTop"; RegisterClass(&k); k.lpfnWndProc = pp; k.hbrBackground = NULL; k.lpszClassName = "TrPic"; RegisterClass(&k);
    for (style = 0; style < 5; style++) {
        bounce = style >= 3;
        st = style == 1 ? WS_CLIPSIBLINGS : 0; fprintf(f, "== %s\n", style == 0 ? "no clipping" : style == 1 ? "WS_CLIPSIBLINGS on both" : style == 2 ? "WS_EX_TRANSPARENT from the beginning" : style == 3 ? "the colour question handed back to the label" : "the same, and the picture a SS_BITMAP label");
        top = CreateWindow("TrTop", "TRSIB", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, 40, 40, 320, 260, NULL, NULL, hi, NULL);
        lab = CreateWindowEx(style == 2 ? 0x20 : 0, "Static", "Text over a picture", WS_CHILD | WS_VISIBLE | WS_GROUP | st, 50, 40, 160, 40, top, NULL, hi, NULL);
        if (style != 2) SetWindowLong(lab, GWL_EXSTYLE, 0x20); os = (WNDPROC)SetWindowLong(lab, GWL_WNDPROC, (LONG)lp);
        if (style == 4) {
            HDC sc = GetDC(NULL), d = CreateCompatibleDC(sc); HBITMAP b = CreateCompatibleBitmap(sc, 240, 140); HGDIOBJ o = SelectObject(d, b); HBRUSH rb = CreateSolidBrush(RGB(255, 0, 0)); SetRect(&r, 0, 0, 240, 140); FillRect(d, &r, rb); SelectObject(d, o); DeleteDC(d); ReleaseDC(NULL, sc); DeleteObject(rb);
            pic = CreateWindow("Static", "", WS_CHILD | WS_VISIBLE | WS_GROUP | 0x0E, 0, 0, 240, 140, top, NULL, hi, NULL); SendMessageW(pic, 0x0172 /* STM_SETIMAGE */, 0, (LPARAM)b);
        } else pic = CreateWindow("TrPic", "", WS_CHILD | WS_VISIBLE | WS_GROUP | st, 0, 0, 240, 140, top, NULL, hi, NULL);
        ShowWindow(top, SW_SHOW); UpdateWindow(top); pump(400); look("shown");
        SetWindowText(lab, "Other text"); pump(300); look("text set");
        GetWindowRect(lab, &r); MapWindowPoints(NULL, top, (POINT *)&r, 2); InvalidateRect(top, &r, TRUE); pump(300); look("window's part under it invalidated");
        InvalidateRect(top, NULL, TRUE); pump(300); look("all invalidated");
        DestroyWindow(top); pump(100);
    }
    fclose(f); return 0;
}
