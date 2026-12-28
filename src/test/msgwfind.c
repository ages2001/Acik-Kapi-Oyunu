/*
 * msgwfind.c - another program finds a message-only window and hears from it (Chrome's second start)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   MSGWFIND           makes the window, starts itself, which looks for it.  Run it through REXLDR.
 */
#include <windows.h>
#include <stdio.h>
#define MSGW ((HWND)(LONG_PTR)-3)
static int bad, g_got; static char g_txt[64];
static void is(const char *t, int ok) { if (!ok) bad++; printf("  %-64s %s\n", t, ok ? "right" : "WRONG"); fflush(stdout); }
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_COPYDATA) { COPYDATASTRUCT *c = (COPYDATASTRUCT *)l; g_got++; if (c->cbData < sizeof g_txt) { memcpy(g_txt, c->lpData, c->cbData); g_txt[c->cbData] = 0; } return 4711; }
    return DefWindowProcW(h, m, w, l);
}
int main(int argc, char **argv)
{
    WNDCLASSW wc; HWND h, f; MSG m; STARTUPINFOA si; PROCESS_INFORMATION pi; char me[MAX_PATH + 8]; DWORD t, code = 99, r = 0;
    if (argc > 1) {                                       /* the second program */
        COPYDATASTRUCT c; DWORD pid = 0;
        if ((f = FindWindowExW(MSGW, NULL, L"RexMsgW", L"C:\\Some Folder\\User Data")) == NULL) return 1;
        if (FindWindowExA(MSGW, NULL, "RexMsgW", "C:\\Some Folder\\User Data") != f) return 2;
        if (FindWindowExW(MSGW, NULL, L"RexMsgW", L"another") || FindWindowExW(MSGW, f, L"RexMsgW", NULL)) return 3;
        if (!GetWindowThreadProcessId(f, &pid) || !pid || pid == GetCurrentProcessId()) return 4;
        c.dwData = 1; c.cbData = 5; c.lpData = "hello";
        if (!SendMessageTimeoutW(f, WM_COPYDATA, 0, (LPARAM)&c, SMTO_ABORTIFHUNG, 10000, &r)) return 5;
        return r == 4711 ? 0 : 6;
    }
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = wp; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = L"RexMsgW"; RegisterClassW(&wc);
    h = CreateWindowExW(0, L"RexMsgW", L"C:\\Some Folder\\User Data", 0, 0, 0, 0, 0, MSGW, NULL, wc.hInstance, NULL);
    is("the message-only window is there", h != NULL); is("this program finds it", FindWindowExW(MSGW, NULL, L"RexMsgW", L"C:\\Some Folder\\User Data") == h);
    is("... by its class alone, and in ANSI", FindWindowExA(MSGW, NULL, "RexMsgW", NULL) == h);
    memset(&si, 0, sizeof si); si.cb = sizeof si; wsprintfA(me, "\"%s\" 2", argv[0]);
    if (!CreateProcessA(NULL, me, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { printf("second program: error %lu\n", GetLastError()); return 1; }
    for (t = GetTickCount(); GetTickCount() - t < 60000; ) { if (MsgWaitForMultipleObjects(1, &pi.hProcess, FALSE, 1000, QS_ALLINPUT) == WAIT_OBJECT_0) break; while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); }
    GetExitCodeProcess(pi.hProcess, &code); printf("  the second program ended with %lu\n", code);
    is("another program finds it, and its data arrive", code == 0 && g_got == 1 && !lstrcmpA(g_txt, "hello"));
    printf("%d wrong\n", bad); return bad;
}
