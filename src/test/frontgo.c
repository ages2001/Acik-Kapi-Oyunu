/*
 * frontgo.c - a window that stands in front goes: does the program keep the foreground?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   FRONTGO        This program has a main window, and a second one that nobody owns.  Another program's window (Program Manager, or
 *                  the shell's) lies between them.  The second one goes, in several ways, and whoever has the foreground afterwards
 *                  is named.  NT 3.51 (measured) takes the next one below, Program Manager.  Run it on a later Windows for comparison.
 */
#include <windows.h>
#include <stdio.h>
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
static void pump(DWORD ms) { DWORD t = GetTickCount(); MSG m; do { while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); } Sleep(10); } while (GetTickCount() - t < ms); }
static const char *who(HWND w, HWND mainw)
{
    static char b[120]; char c[60]; DWORD pid = 0;
    if (!w) return "nobody";
    if (w == mainw) return "the main window";
    GetWindowThreadProcessId(w, &pid); c[0] = 0; GetClassNameA(w, c, sizeof c); sprintf(b, "%s \"%s\"", pid == GetCurrentProcessId() ? "an own window" : "ANOTHER PROGRAM", c); return b;
}
int main(int argc, char **argv)
{
    static const char *const t[] = { "ShowWindow(SW_HIDE)", "DestroyWindow", "SetWindowPos(SWP_HIDEWINDOW)", "SW_HIDE, tool window", "SW_HIDE, owned", "DestroyWindow, owned", "WM_CLOSE to it", "SW_MINIMIZE" };
    WNDCLASSA c; HWND m, p, o; int i, bad = 0; FILE *f = argc > 1 ? fopen(argv[1], "w") : stdout; DWORD v = GetVersion(); if (!f) f = stdout;
    ZeroMemory(&c, sizeof c); c.lpfnWndProc = wp; c.hInstance = GetModuleHandleA(NULL); c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); c.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW); c.lpszClassName = "FrontGo";
    RegisterClassA(&c); m = CreateWindowExA(0, "FrontGo", "main", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 400, 300, NULL, NULL, c.hInstance, NULL);
    SetForegroundWindow(m); pump(700); fprintf(f, "Windows %d.%d\n", LOBYTE(LOWORD(v)), HIBYTE(LOWORD(v)));
    o = FindWindowA("Progman", NULL); if (!o || !IsWindowVisible(o)) o = FindWindowA("CabinetWClass", NULL); if (!o) o = FindWindowA("Shell_TrayWnd", NULL);
    for (i = 0; i < 8; i++) {
        HWND w;
        p = CreateWindowExA(i == 3 ? WS_EX_TOOLWINDOW : 0, "FrontGo", "second", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, 200, 120, 260, 160, i == 4 || i == 5 ? m : NULL, NULL, c.hInstance, NULL);
        if (o) { SetForegroundWindow(o); pump(400); }                       /* the other program over the main window ... */
        ShowWindow(p, SW_SHOW); SetForegroundWindow(p); pump(500);          /* ... and the second one over that */
        w = GetForegroundWindow(); if (w != p) fprintf(f, "  (the second window did not come to the front: %s)\n", who(w, m));
        if (i == 0 || i == 3 || i == 4) ShowWindow(p, SW_HIDE); else if (i == 1 || i == 5) DestroyWindow(p); else if (i == 2) SetWindowPos(p, NULL, 0, 0, 0, 0, SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); else if (i == 6) SendMessageA(p, WM_CLOSE, 0, 0); else ShowWindow(p, SW_MINIMIZE);
        pump(700); w = GetForegroundWindow(); fprintf(f, "  %-30s %s\n", t[i], who(w, m)); if (w != m) bad++;
        if (IsWindow(p)) DestroyWindow(p); pump(200);
    }
    fprintf(f, "%d not at the main window\n", bad); if (f != stdout) fclose(f); DestroyWindow(m); return bad;
}
