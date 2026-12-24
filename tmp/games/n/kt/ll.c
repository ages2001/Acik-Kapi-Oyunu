/* ll.c - low-level keyboard and mouse hooks (test tool of the games worker): writes D:\LL.TXT */
#define _WIN32_WINNT 0x501
#include <windows.h>
#include <stdio.h>
static FILE *o; static HHOOK k1, k2, m1; static int n1, n2, mm, mb, arrived, thr;
static LRESULT CALLBACK P1(int c, WPARAM w, LPARAM l) { KBDLLHOOKSTRUCT *k = (void *)l; n1++; if (GetCurrentThreadId() != (DWORD)thr) fprintf(o, "wrong thread\n"); fprintf(o, "first  %lx vk %lx scan %lx fl %lx\n", (long)w, k->vkCode, k->scanCode, k->flags); if (k->vkCode == 'A') return 1; return CallNextHookEx(k1, c, w, l); }
static LRESULT CALLBACK P2(int c, WPARAM w, LPARAM l) { KBDLLHOOKSTRUCT *k = (void *)l; LRESULT r; n2++; r = CallNextHookEx(NULL, c, w, l); fprintf(o, "second %lx vk %lx: next says %ld\n", (long)w, k->vkCode, (long)r); return r; }
static LRESULT CALLBACK M1(int c, WPARAM w, LPARAM l) { MSLLHOOKSTRUCT *k = (void *)l; if (w == WM_MOUSEMOVE) mm++; else { mb++; fprintf(o, "mouse %lx at %ld,%ld\n", (long)w, k->pt.x, k->pt.y); } return CallNextHookEx(m1, c, w, l); }
static LRESULT CALLBACK W(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_KEYDOWN || m == WM_CHAR) { arrived++; fprintf(o, "window %x %lx\n", m, (long)a); if (m == WM_KEYDOWN && a == VK_F5) { fprintf(o, "unhook %d %d\n", UnhookWindowsHookEx(k2), UnhookWindowsHookEx(k2)); } if (m == WM_KEYDOWN && a == VK_ESCAPE) DestroyWindow(w); return 0; }
    if (m == WM_LBUTTONDOWN) fprintf(o, "window: button\n");
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(w, m, a, b);
}
int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR c, int s)
{
    WNDCLASSA k = { 0, W, 0, 0, h, 0, 0, (HBRUSH)(COLOR_WINDOW + 1), 0, "LLT" }; MSG m; HHOOK b;
    o = fopen("D:\\LL.TXT", "w"); thr = GetCurrentThreadId(); RegisterClassA(&k); CreateWindowA("LLT", "LL", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 300, 200, 0, 0, h, 0);
    b = SetWindowsHookExA(WH_KEYBOARD_LL, NULL, h, 0); fprintf(o, "no function: %p error %ld\n", b, GetLastError());
    b = SetWindowsHookExA(WH_KEYBOARD_LL, P1, h, thr); fprintf(o, "one thread: %p error %ld\n", b, GetLastError()); if (b) UnhookWindowsHookEx(b);
    k1 = SetWindowsHookExA(WH_KEYBOARD_LL, P1, h, 0); k2 = SetWindowsHookExW(WH_KEYBOARD_LL, P2, NULL, 0); m1 = SetWindowsHookExW(WH_MOUSE_LL, M1, h, 0);
    fprintf(o, "hooks %p %p %p\n", k1, k2, m1);
    while (GetMessageA(&m, 0, 0, 0)) { TranslateMessage(&m); DispatchMessageA(&m); fflush(o); }
    fprintf(o, "unhook %d %d\ncounts %d %d moves %d buttons %d arrived %d\n", UnhookWindowsHookEx(k1), UnhookWindowsHookEx(m1), n1, n2, mm > 0, mb, arrived); fclose(o); return 0;
}
