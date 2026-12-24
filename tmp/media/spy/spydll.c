#include <windows.h>
#include <stdarg.h>
/* logs the size and place messages of a thread's windows */
static HANDLE g_f = INVALID_HANDLE_VALUE;
__declspec(dllexport) LRESULT CALLBACK SpyProc(int code, WPARAM w, LPARAM l)
{
    CWPSTRUCT *c = (CWPSTRUCT *)l;
    if (code >= 0 && (c->message == WM_SIZE || c->message == WM_WINDOWPOSCHANGED || c->message == WM_WINDOWPOSCHANGING || c->message == WM_SHOWWINDOW || c->message == 0x421 || c->message == 0x361)) {
        char b[400], k[60]; RECT r, x; DWORD n; WINDOWPOS *p = (WINDOWPOS *)c->lParam;
        k[0] = 0; GetClassNameA(c->hwnd, k, sizeof k); GetClientRect(c->hwnd, &r); GetWindowRect(c->hwnd, &x);
        if (c->message == WM_SIZE) wsprintfA(b, "%lu %08lX %-20s WM_SIZE %u,%u   client %ldx%ld\r\n", GetTickCount(), (DWORD)c->hwnd, k, LOWORD(c->lParam), HIWORD(c->lParam), r.right, r.bottom);
        else if (c->message == WM_SHOWWINDOW || c->message == 0x421 || c->message == 0x361) wsprintfA(b, "%lu %08lX %-20s message %04X %ld\r\n", GetTickCount(), (DWORD)c->hwnd, k, c->message, (DWORD)c->wParam);
        else wsprintfA(b, "%lu %08lX %-20s %s %d,%d %dx%d flags %04X   now %ld,%ld %ldx%ld\r\n", GetTickCount(), (DWORD)c->hwnd, k, c->message == WM_WINDOWPOSCHANGED ? "POSCHANGED " : "POSCHANGING", p->x, p->y, p->cx, p->cy, p->flags, x.left, x.top, x.right - x.left, x.bottom - x.top);
        if (g_f == INVALID_HANDLE_VALUE) { g_f = CreateFileA("D:\\MED\\SPY.TXT", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL); SetFilePointer(g_f, 0, NULL, FILE_END); }
        WriteFile(g_f, b, lstrlenA(b), &n, NULL);
    }
    return CallNextHookEx(NULL, code, w, l);
}
BOOL WINAPI DllMain(HINSTANCE i, DWORD why, LPVOID r) { if (why == DLL_PROCESS_DETACH && g_f != INVALID_HANDLE_VALUE) CloseHandle(g_f); return TRUE; }
