/* captst.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * A window whose client area covers its title bar (WM_NCCALCSIZE answered with
 * nothing taken) and paints green: a new text and another active window must
 * not bring the system's title bar.  An ordinary window beside it for
 * comparison: there the new text has to appear.  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static int bad;
static LRESULT CALLBACK own(HWND h, UINT m, WPARAM w, LPARAM l) { PAINTSTRUCT p; RECT r; HBRUSH b; if (m == WM_NCCALCSIZE) return 0; if (m == WM_NCPAINT) return 0; if (m == WM_PAINT) { BeginPaint(h, &p); GetClientRect(h, &r); b = CreateSolidBrush(RGB(0, 255, 0)); FillRect(p.hdc, &r, b); DeleteObject(b); EndPaint(h, &p); return 0; } return DefWindowProcA(h, m, w, l); }
static LRESULT CALLBACK own2(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_NCPAINT) return DefWindowProcA(h, m, w, l); return own(h, m, w, l); }      /* (Chrome, Electron: the frame is DefWindowProc's) */
static LRESULT CALLBACK own3(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_NCCALCSIZE) { RECT *r = (RECT *)l; int f = GetSystemMetrics(SM_CXFRAME); r->left += f; r->right -= f; r->bottom -= f; return 0; } if (m == WM_NCPAINT) return DefWindowProcA(h, m, w, l); return own(h, m, w, l); }
static void pump(DWORD ms) { DWORD t = GetTickCount(); MSG m; while (GetTickCount() - t < ms) { while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); Sleep(10); } }
static int count(HWND h, COLORREF c) { RECT r; HDC d = GetDC(NULL); int x, y, n = 0; GetWindowRect(h, &r); for (y = r.top + 2; y < r.top + 22; y += 3) for (x = r.left + 4; x < r.right - 4; x += 2) if (GetPixel(d, x, y) != c) n++; ReleaseDC(NULL, d); return n; }
static void is(const char *what, int n, int want) { int ok = want ? n > 0 : n == 0; if (!ok) bad++; printf("%-52s %d  %s\n", what, n, ok ? "right" : "WRONG"); fflush(stdout); }
int main(void)
{
    WNDCLASSA c; HWND a, b; int k0, k1; char t[40];
    memset(&c, 0, sizeof c); c.lpfnWndProc = own; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "CapOwn"; RegisterClassA(&c); c.lpfnWndProc = DefWindowProcA; c.lpszClassName = "CapSys"; c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA(&c);
    b = CreateWindowA("CapSys", "x", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 250, 240, 100, NULL, NULL, c.hInstance, NULL);
    a = CreateWindowA("CapOwn", "x", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 100, 240, 100, NULL, NULL, c.hInstance, NULL);
    SetWindowPos(a, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED); SetForegroundWindow(a); InvalidateRect(a, NULL, FALSE); pump(500);
    is("own title bar: pixels not green at the start", count(a, RGB(0, 255, 0)), 0);
    SetWindowTextA(a, "A new title for this window"); pump(100); is("... after a new text", count(a, RGB(0, 255, 0)), 0);
    GetWindowTextA(a, t, sizeof t); is("... the text is set (0: yes)", strcmp(t, "A new title for this window"), 0);
    SetForegroundWindow(b); pump(200); is("... another window is active", count(a, RGB(0, 255, 0)), 0);
    SetForegroundWindow(a); pump(200); is("... active again", count(a, RGB(0, 255, 0)), 0); is("... it is visible (0: yes)", !IsWindowVisible(a), 0);
    k0 = count(b, GetSysColor(COLOR_INACTIVECAPTION)); SetWindowTextA(b, "MMMMMMMMMMMMMM"); pump(100); k1 = count(b, GetSysColor(COLOR_INACTIVECAPTION)); is("ordinary window: the title bar shows the new text", k1 - k0, 1);
    DestroyWindow(a); DestroyWindow(b);
    c.hbrBackground = NULL; c.lpfnWndProc = own2; c.lpszClassName = "CapOwn2"; RegisterClassA(&c); c.lpfnWndProc = own3; c.lpszClassName = "CapOwn3"; RegisterClassA(&c);
    a = CreateWindowA("CapOwn2", "x", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 100, 240, 100, NULL, NULL, c.hInstance, NULL); SetWindowPos(a, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED); SetForegroundWindow(a); InvalidateRect(a, NULL, FALSE); pump(300);
    SendMessageA(a, WM_NCPAINT, 1, 0); is("DefWindowProc paints its frame (all of it)", count(a, RGB(0, 255, 0)), 0); InvalidateRect(a, NULL, FALSE); pump(100);
    RedrawWindow(a, NULL, NULL, RDW_FRAME | RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOERASE); pump(100); is("... RedrawWindow with RDW_FRAME", count(a, RGB(0, 255, 0)), 0); DestroyWindow(a);
    a = CreateWindowA("CapOwn3", "x", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 100, 240, 100, NULL, NULL, c.hInstance, NULL); SetWindowPos(a, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED); SetForegroundWindow(a); InvalidateRect(a, NULL, FALSE); pump(300);
    { RECT r; HDC d = GetDC(NULL); int n; GetWindowRect(a, &r); PatBlt(d, r.left, r.top + 40, 2, 20, WHITENESS); PatBlt(d, r.left, r.top + 40, 1, 20, WHITENESS); SetPixel(d, r.left + 1, r.top + 50, RGB(255, 0, 255));
      SendMessageA(a, WM_NCPAINT, 1, 0); is("own title bar, the system's borders: no title bar", count(a, RGB(0, 255, 0)), 0); n = GetPixel(d, r.left + 1, r.top + 50) == RGB(255, 0, 255); is("... the border is painted (0: yes)", n, 0); ReleaseDC(NULL, d); }
    printf("%d wrong\n", bad); return bad;
}
