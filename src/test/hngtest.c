/* hngtest.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * A window that draws its own title bar (its client area is the whole window,
 * as Office 2007 and today's browsers do) takes no message for SECS seconds
 * while a window over it goes away.  What did the system paint, and does the
 * program get its WM_PAINT afterwards?   HNGTEST [SECS] */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static HWND top, kid; static HINSTANCE hi; static int np, nk, nnc, nna, ner; static HANDLE go;
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    PAINTSTRUCT p; HBRUSH b; HDC dc; RECT r;
    switch (m) {
    case WM_NCCALCSIZE: if (h == top || !top) return 0; break;
    case WM_NCPAINT: nnc++; if (h == top) return 0; break;
    case WM_NCACTIVATE: nna++; return TRUE;
    case WM_ERASEBKGND: ner++; return 1;
    case WM_PAINT:
        dc = BeginPaint(h, &p); GetClientRect(h, &r);
        b = CreateSolidBrush(h == kid ? RGB(255, 0, 0) : RGB(0, 255, 0)); FillRect(dc, &r, b); DeleteObject(b); EndPaint(h, &p);
        if (h == kid) nk++; else np++;
        return 0;
    case WM_DESTROY: if (h == top) PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(h, m, w, l);
}
static DWORD WINAPI cover(LPVOID x)
{
    HWND h = CreateWindowExA(8, "STATIC", "over", WS_POPUP | WS_BORDER | WS_VISIBLE, 60, 60, 200, 200, 0, 0, hi, 0); MSG m; DWORD t0 = GetTickCount();
    (void)x; UpdateWindow(h); SetEvent(go);
    while (GetTickCount() - t0 < 1500) { while (PeekMessageA(&m, 0, 0, 0, 1)) DispatchMessageA(&m); Sleep(20); }
    DestroyWindow(h);
    t0 = GetTickCount(); while (GetTickCount() - t0 < 500) { while (PeekMessageA(&m, 0, 0, 0, 1)) DispatchMessageA(&m); Sleep(20); }
    return 0;
}
static const char *col(COLORREF c) { static char b[4][20]; static int i; i = (i + 1) & 3; sprintf(b[i], "%s(%06lx)", c == RGB(255, 0, 0) ? "child" : c == RGB(0, 255, 0) ? "window" : "OTHER", (DWORD)c); return b[i]; }
static void look(const char *t)
{
    HDC s = GetDC(0);
    printf("%-22s caption %s  over child %s  below %s  | paints %d/%d ncpaint %d ncactivate %d erase %d\n", t, col(GetPixel(s, 100, 58)), col(GetPixel(s, 100, 90)), col(GetPixel(s, 100, 200)), np, nk, nnc, nna, ner);
    ReleaseDC(0, s); np = nk = nnc = nna = ner = 0;
}
static void pump(DWORD ms) { MSG m; DWORD t0 = GetTickCount(); while (GetTickCount() - t0 < ms) { while (PeekMessageA(&m, 0, 0, 0, 1)) DispatchMessageA(&m); Sleep(10); } }
int main(int c, char **v)
{
    WNDCLASSA w; DWORD id; int secs = c > 1 ? atoi(v[1]) : 10; HWND a;
    hi = GetModuleHandleA(0); go = CreateEventA(0, 1, 0, 0);
    ZeroMemory(&w, sizeof w); w.lpfnWndProc = proc; w.hInstance = hi; w.lpszClassName = "RexHng"; w.hCursor = LoadCursorA(0, (LPCSTR)IDC_ARROW); w.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassA(&w);
    top = CreateWindowExA(0, "RexHng", "hang", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 40, 50, 300, 250, 0, 0, hi, 0);
    a = CreateWindowExA(0, "RexHng", "", WS_CHILD | WS_VISIBLE, 0, 0, 300, 80, top, 0, hi, 0); kid = a;
    SetWindowPos(top, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | 0x20);
    ShowWindow(top, SW_SHOW); SetForegroundWindow(top); InvalidateRect(kid, 0, 1); pump(1500);
    look("before");
    CloseHandle(CreateThread(0, 0, cover, 0, 0, &id)); WaitForSingleObject(go, 5000); pump(300);
    np = nk = nnc = nna = ner = 0;
    Sleep(4000); look("asleep 4 s"); if (secs > 4) Sleep((secs - 4) * 1000); look("asleep to the end");
    pump(2500); look("awake 2.5 s");
    return 0;
}
