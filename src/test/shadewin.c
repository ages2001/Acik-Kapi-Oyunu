/* shadewin.c - a dialog with four shadow windows around it, as JUCE makes them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The window behind changes its colour every second.  On Windows 2000 and
 * later there is a soft shadow; before, there must be none - no black spots at
 * the corners, no strip of the old colour.  The popup moves to and fro.  */
#define _WIN32_WINNT 0x0500
#include <windows.h>
#include <string.h>
typedef BOOL (WINAPI *ULW)(HWND, HDC, POINT *, SIZE *, HDC, POINT *, COLORREF, BLENDFUNCTION *, DWORD);
static ULW ulw; static HWND top, pop, sh[4]; static int n;
static void shade(int i, int x, int y, int w, int h)
{
    BITMAPINFO bi; DWORD *b; HDC sc = GetDC(NULL), m = CreateCompatibleDC(sc); HBITMAP bm; POINT p, z; SIZE s; BLENDFUNCTION f; int a, c;
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    bm = CreateDIBSection(m, &bi, DIB_RGB_COLORS, (void **)&b, NULL, 0);
    if (bm) {
        for (a = 0; a < h; a++) for (c = 0; c < w; c++) b[a * w + c] = (DWORD)(0x90 * (w > h ? (i == 0 ? a : h - a) : (i == 2 ? c : w - c)) / (w > h ? h : w)) << 24;
        SelectObject(m, bm); p.x = x; p.y = y; z.x = z.y = 0; s.cx = w; s.cy = h; f.BlendOp = 0; f.BlendFlags = 0; f.SourceConstantAlpha = 255; f.AlphaFormat = 1;
        ulw(sh[i], sc, &p, &s, m, &z, 0, &f, 2 /* ULW_ALPHA */);
    }
    DeleteDC(m); if (bm) DeleteObject(bm); ReleaseDC(NULL, sc);
}
static void place(int x, int y)
{
    SetWindowPos(pop, NULL, x, y, 220, 120, SWP_NOZORDER | SWP_NOACTIVATE);
    shade(0, x - 10, y - 10, 240, 10); shade(1, x - 10, y + 120, 240, 10); shade(2, x - 10, y, 10, 120); shade(3, x + 220, y, 10, 120);
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_TIMER) { n++; InvalidateRect(top, NULL, TRUE); if (n % 3 == 0) place(120 + (n % 2) * 40, 120); return 0; }
    if (m == WM_ERASEBKGND) { RECT r; HBRUSH b = CreateSolidBrush(h == pop ? RGB(255, 255, 255) : h == top ? (n & 1 ? RGB(0, 128, 0) : RGB(255, 255, 0)) : RGB(255, 0, 255)); GetClientRect(h, &r); FillRect((HDC)w, &r, b); DeleteObject(b); return 1; }
    if (m == WM_KEYDOWN || (m == WM_DESTROY && h == top)) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(h, m, w, l);
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE pi, LPSTR cl, int cs)
{
    WNDCLASSA c; MSG m; int i; HMODULE u = GetModuleHandleA("USER32.DLL"); (void)pi; (void)cl; (void)cs;
    ulw = (ULW)GetProcAddress(u, "UpdateLayeredWindow");
    if (!ulw) { MessageBoxA(NULL, "UpdateLayeredWindow is missing", "SHADEWIN", 0); return 1; }
    memset(&c, 0, sizeof c); c.lpfnWndProc = proc; c.hInstance = hi; c.lpszClassName = "SHADEWIN"; c.hCursor = LoadCursor(NULL, IDC_ARROW); RegisterClassA(&c);
    top = CreateWindowExA(0, "SHADEWIN", "SHADEWIN", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN, 40, 40, 480, 320, NULL, NULL, hi, NULL);
    for (i = 0; i < 4; i++) { sh[i] = CreateWindowExA(0x80000 /* WS_EX_LAYERED */ | WS_EX_TOOLWINDOW, "SHADEWIN", "", WS_POPUP, 0, 0, 10, 10, top, NULL, hi, NULL); }
    pop = CreateWindowExA(0, "SHADEWIN", "", WS_POPUP, 120, 120, 220, 120, top, NULL, hi, NULL);
    ShowWindow(pop, SW_SHOWNOACTIVATE);
    for (i = 0; i < 4; i++) ShowWindow(sh[i], SW_SHOWNOACTIVATE);
    place(120, 120); SetTimer(top, 1, 1000, NULL);
    while (GetMessageA(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessageA(&m); }
    return 0;
}
