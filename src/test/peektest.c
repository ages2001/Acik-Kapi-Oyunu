/* peektest.c - PeekMessage with the PM_QS_ flags: which kind of message comes, and does it stay in the queue?   by the Retro Driver Consortium (initial development: ages2001) */
#include <windows.h>
#include <stdio.h>
static FILE *o; static int bad;
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }
static void want(const char *what, HWND h, UINT kinds, UINT rm, UINT msg)
{
    MSG m; BOOL r; m.message = 0; SetLastError(0); r = PeekMessageA(&m, h, 0, 0, (kinds << 16) | rm);
    if (!r) m.message = 0;
    fprintf(o, "%-44s %4x (wanted %4x) error %lu%s\n", what, m.message, msg, GetLastError(), m.message == msg ? "" : "   <---"); if (m.message != msg) bad++;
}
int main(int c, char **v)
{
    WNDCLASSA k; HWND h; MSG m; o = fopen(c > 1 ? v[1] : "PEEK.TXT", "w"); if (!o) return 1;
    memset(&k, 0, sizeof k); k.lpfnWndProc = wp; k.hInstance = GetModuleHandleA(NULL); k.lpszClassName = "RXPEEK"; RegisterClassA(&k);
    h = CreateWindowA("RXPEEK", "Peek", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10, 200, 100, NULL, NULL, k.hInstance, NULL);
    UpdateWindow(h); while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
    PostMessageA(h, WM_USER + 7, 0, 0);
    want("posted; paint + sent asked", NULL, QS_PAINT | QS_SENDMESSAGE, PM_REMOVE, 0);
    want("posted; input asked", NULL, 7, PM_REMOVE, 0);
    want("posted; posted asked, not taken", NULL, 0x98, PM_NOREMOVE, WM_USER + 7);
    InvalidateRect(h, NULL, TRUE);
    want("posted + paint; paint + sent asked", NULL, QS_PAINT | QS_SENDMESSAGE, PM_REMOVE, WM_PAINT);
    want("posted + paint; posted asked", h, 0x98, PM_REMOVE, WM_USER + 7);
    want("paint; posted asked", h, 0x98, PM_REMOVE, 0);
    ValidateRect(h, NULL);
    PostMessageA(h, WM_USER + 9, 0, 0); PostMessageA(h, WM_COMMAND, 1, 0);
    want("two posted; the first", NULL, 0x98, PM_REMOVE, WM_USER + 9);
    want("two posted; the second", NULL, 0x98, PM_REMOVE, WM_COMMAND);
    SetTimer(h, 1, 10, NULL); Sleep(200);
    want("timer; paint asked", h, QS_PAINT, PM_REMOVE, 0);
    want("timer; posted asked", h, 0x98, PM_REMOVE, WM_TIMER);
    KillTimer(h, 1); PostThreadMessageA(GetCurrentThreadId(), WM_USER + 3, 0, 0);
    want("thread message; posted asked", NULL, 0x98, PM_REMOVE, WM_USER + 3);
    PostMessageA(h, WM_KEYDOWN, 'A', 0);
    want("key posted; input asked", h, 7, PM_REMOVE, WM_KEYDOWN);
    fprintf(o, "%d wrong\n", bad); fclose(o); return bad;
}
