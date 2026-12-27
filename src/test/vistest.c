/* vistest.c - what happens to a window's visible region when WS_VISIBLE is
 * toggled with SetWindowLong around WM_SETTEXT (Firefox's nsWindow does that)
 * while another thread draws into the window with GetDC.  Writes
 * C:\REXT\VISTEST.TXT.  by the Retro Driver Consortium (initial development: ages2001) (RetroExtender test) */
#include <windows.h>
#include <stdio.h>
static HWND g_w; static volatile LONG g_type = -1, g_n, g_quit; static RECT g_rc; static volatile LONG g_col;
static FILE *g_f;
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
static DWORD WINAPI worker(LPVOID p)
{
    (void)p;
    while (!g_quit) {
        HDC dc = GetDC(g_w); RECT r; HBRUSH b;
        g_type = GetClipBox(dc, &r); g_rc = r;
        b = CreateSolidBrush(g_col ? RGB(0, 160, 0) : RGB(200, 0, 0));
        SetRect(&r, 0, 0, 400, 300); FillRect(dc, &r, b); DeleteObject(b);
        ReleaseDC(g_w, dc); InterlockedIncrement((LONG *)&g_n);
        Sleep(60);
    }
    return 0;
}
static void pump(DWORD ms)
{
    DWORD t = GetTickCount(); MSG m;
    while (GetTickCount() - t < ms) {
        while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
        Sleep(10);
    }
}
static void note(const char *what)
{
    pump(700);
    fprintf(g_f, "%-44s clip=%ld (%ld,%ld,%ld,%ld) visible=%d style=%08lx draws=%ld\r\n", what, g_type,
            g_rc.left, g_rc.top, g_rc.right, g_rc.bottom, IsWindowVisible(g_w), GetWindowLongA(g_w, GWL_STYLE), g_n);
    fflush(g_f);
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE hp, LPSTR cl, int sh)
{
    WNDCLASSA wc; DWORD tid; LONG s; int i;
    (void)hp; (void)cl; (void)sh;
    g_f = fopen("C:\\REXT\\VISTEST.TXT", "wb"); if (!g_f) return 1;
    fprintf(g_f, "GetVersion=%08lx  clip: 0=ERROR 1=NULLREGION 2=SIMPLEREGION 3=COMPLEX\r\n", GetVersion());
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = wp; wc.hInstance = hi; wc.lpszClassName = "RexVisTest";
    wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH); wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassA(&wc);
    g_w = CreateWindowExA(0, "RexVisTest", "vis test", WS_OVERLAPPEDWINDOW, 60, 60, 420, 340, NULL, NULL, hi, NULL);
    ShowWindow(g_w, SW_SHOW); UpdateWindow(g_w);
    CreateThread(NULL, 0, worker, NULL, 0, &tid);
    note("start");
    for (i = 0; i < 3; i++) {
        s = GetWindowLongA(g_w, GWL_STYLE);
        SetWindowLongA(g_w, GWL_STYLE, s & ~WS_VISIBLE);
        Sleep(150);                                  /* the other thread draws meanwhile */
        DefWindowProcA(g_w, WM_SETTEXT, 0, (LPARAM)"title set while hidden");
        SetWindowLongA(g_w, GWL_STYLE, s);
        note("after SetWindowLong(~WS_VISIBLE) dance");
    }
    g_col = 1;
    note("green phase (same state)");
    InvalidateRect(g_w, NULL, TRUE); UpdateWindow(g_w);      note("  remedy InvalidateRect+UpdateWindow");
    RedrawWindow(g_w, NULL, NULL, RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN); note("  remedy RedrawWindow(FRAME)");
    SetWindowPos(g_w, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    note("  remedy SetWindowPos(FRAMECHANGED)");
    ShowWindow(g_w, SW_SHOWNA);                              note("  remedy ShowWindow(SW_SHOWNA)");
    ShowWindow(g_w, SW_HIDE); ShowWindow(g_w, SW_SHOWNA);    note("  remedy hide+show");
    g_col = 0;
    for (i = 0; i < 3; i++) {
        SendMessageA(g_w, WM_SETREDRAW, FALSE, 0);
        Sleep(150);
        DefWindowProcA(g_w, WM_SETTEXT, 0, (LPARAM)"title set with WM_SETREDRAW");
        SendMessageA(g_w, WM_SETREDRAW, TRUE, 0);
        note("after WM_SETREDRAW dance");
    }
    g_col = 1; note("green phase 2");
    g_quit = 1; Sleep(200);
    fprintf(g_f, "done\r\n"); fclose(g_f);
    return 0;
}
