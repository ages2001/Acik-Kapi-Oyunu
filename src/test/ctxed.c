/* ctxed.c - an edit field and its menu by hand: right button, then a key; beside the field the window shows a menu itself.  Each second the field's text and whether the window
 * still answers.  CTXED OUT.TXT SECONDS FLAGS-OF-TRACKPOPUPMENU WHAT MESSAGE; by the Retro Driver Consortium (initial development: ages2001) */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
static HWND t, e; static UINT fl = TPM_RIGHTBUTTON;
static int start = -1; static UINT on = WM_RBUTTONUP; static volatile int done;
static DWORD WINAPI kick(void *x) { done = 0; while (!done) { Sleep(50); PostMessageA((HWND)x, WM_NULL, 0, 0); } return 0; }        /* wakes the menu's loop */
static LRESULT CALLBACK top(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_DESTROY) PostQuitMessage(0);
    if (m == on || m == WM_USER) {       /* a menu of the window's own; before it another thing each time */
        static int k = -1; HMENU n; POINT p; char b[40]; LPARAM away = MAKELONG(-20, -20);
        if (m == on) k = start >= 0 ? start : (k + 1) % 8;
        wsprintfA(b, "Edit field %d", k); SetWindowTextA(h, b);
        if (k == 6 && m == on) { PostMessageA(h, WM_USER, 0, 0); return 0; }
        n = CreatePopupMenu(); AppendMenuA(n, MF_STRING, 1, "&One"); AppendMenuA(n, MF_STRING, 2, "&Two"); GetCursorPos(&p);
        if (k == 1) PostMessageA(h, WM_RBUTTONUP, 0, away); if (k == 2) PostMessageA(h, WM_LBUTTONUP, 0, away); if (k == 3) PostMessageA(h, WM_MOUSEMOVE, 0, away);
        if (k == 4) PostMessageA(h, WM_KEYDOWN, VK_DOWN, 1); if (k == 5) SetFocus(h); if (k == 7) { DWORD id; CloseHandle(CreateThread(NULL, 0, kick, (LPVOID)h, 0, &id)); }
        TrackPopupMenu(n, fl, p.x, p.y, 0, h, NULL); DestroyMenu(n); done = 1; return 0;
    }
    if (m == WM_COMMAND && !l) SetWindowTextA(h, w == 1 ? "One" : "Two"); return DefWindowProcA(h, m, w, l); }
static DWORD WINAPI ui(void *x)
{
    WNDCLASSA wc; MSG m; (void)x;
    memset(&wc, 0, sizeof wc); wc.hInstance = GetModuleHandleA(NULL); wc.lpfnWndProc = top; wc.lpszClassName = "CTXED"; wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); wc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW); RegisterClassA(&wc);
    t = CreateWindowA("CTXED", "Edit field", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 300, 160, NULL, NULL, wc.hInstance, NULL);
    e = CreateWindowA("EDIT", "hello world", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 20, 20, 200, 28, t, (HMENU)5, wc.hInstance, NULL);
    SetFocus(e); SendMessageA(e, EM_SETSEL, 0, 5);
    while (GetMessageA(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessageA(&m); }
    return 0;
}
int main(int ac, char **av)
{
    int i, n = ac > 2 ? atoi(av[2]) : 20; DWORD id; char b[80]; FILE *o = fopen(ac > 1 ? av[1] : "C:\\CTXED.TXT", "w");
    if (!o) return 99;
    if (ac > 3) fl = (UINT)atoi(av[3]);
    if (ac > 4) start = atoi(av[4]);
    if (ac > 5) on = (UINT)atoi(av[5]);
    CreateThread(NULL, 0, ui, NULL, 0, &id);
    for (i = 0; i < n; i++) { Sleep(1000); b[0] = 0; if (SendMessageTimeoutA(e, WM_GETTEXT, 80, (LPARAM)b, SMTO_BLOCK, 900, &id)) fprintf(o, "%2d '%s' front %p\n", i, b, (void *)GetForegroundWindow()); else fprintf(o, "%2d no answer\n", i); fflush(o); }
    fclose(o); ExitProcess(0); return 0;
}
