/* hk.c: what SetWindowsHookEx answers for kinds the system may not know, and whether the keyboard and mouse live on */
#include <windows.h>
#include <stdio.h>
static FILE *o; static int n;
static LRESULT CALLBACK hp(int c, WPARAM w, LPARAM l) { n++; return CallNextHookEx(0, c, w, l); }
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_KEYDOWN || m == WM_LBUTTONDOWN) { fprintf(o, "msg %x w=%x, hook calls so far %d\n", m, (unsigned)a, n); fflush(o); }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(w, m, a, b);
}
int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR c, int s)
{
    WNDCLASSA k; MSG m; HHOOK x; int i; static const int kind[] = { 12, 13, 14, 15, 99 };
    o = fopen("D:\\HK.TXT", "w"); if (!o) return 1;
    for (i = 0; i < 5; i++) {
        SetLastError(0); x = SetWindowsHookExA(kind[i], hp, h, 0); fprintf(o, "kind %d, all threads: %p err %lu\n", kind[i], x, GetLastError()); fflush(o); if (x) { BOOL r = UnhookWindowsHookEx(x); fprintf(o, "   unhook %d\n", r); }
        SetLastError(0); x = SetWindowsHookExA(kind[i], hp, h, GetCurrentThreadId()); fprintf(o, "kind %d, this thread: %p err %lu\n", kind[i], x, GetLastError()); fflush(o); if (x) { BOOL r = UnhookWindowsHookEx(x); fprintf(o, "   unhook %d\n", r); }
    }
    memset(&k, 0, sizeof k); k.lpfnWndProc = wp; k.hInstance = h; k.lpszClassName = "hk"; k.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA(&k);
    CreateWindowA("hk", "HK", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 50, 50, 300, 200, 0, 0, h, 0);
    x = SetWindowsHookExA(13, hp, h, 0); fprintf(o, "13 stays: %p\n", x); fflush(o);
    while (GetMessageA(&m, 0, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageA(&m); }
    fprintf(o, "end, hook calls %d\n", n); fclose(o); return 0;
}
