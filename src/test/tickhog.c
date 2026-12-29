/*
 * tickhog.c - how much of the processor is left to others beside a window that is busy with its own timer?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   TICKHOG [FILE [/D]]     a window in front works 60 ms at each tick of a 30 ms timer; the same program, started a second time without a window,
 *                      counts.  Then the timer stops, and the thread must have its own priority again.  (Google Chrome's updater and the installer
 *                      behind it; /D: through IsDialogMessage, as there.)  Alone and through REXLDR.
 *
 *   i686-w64-mingw32-gcc -Os -s -mno-sse -o TICKHOG.EXE tickhog.c -lgdi32
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static volatile LONG *cnt; static int ticks, dlg; static HWND win;
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_TIMER && w == 1) { DWORD t = GetTickCount(); while (GetTickCount() - t < 60) ; ticks++; return 0; }
    return DefWindowProcA(h, m, w, l);
}
static void pump(DWORD ms) { MSG m; DWORD t = GetTickCount(); while (GetTickCount() - t < ms) { if (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { if (dlg && IsDialogMessageA(win, &m)) continue; TranslateMessage(&m); DispatchMessageA(&m); } else WaitMessage(); } }
int main(int argc, char **argv)
{
    HANDLE map = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, "RexTickHog"); FILE *o; WNDCLASSA c; HWND h; char me[MAX_PATH], cl[MAX_PATH + 8]; STARTUPINFOA si; PROCESS_INFORMATION pi; LONG a, b, k; DWORD v = GetVersion(); int p0, p1, p2, bad;
    cnt = (volatile LONG *)MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0); if (!cnt) return 97;
    if (argc > 1 && !strcmp(argv[1], "/C")) { DWORD i; for (;;) { for (i = 0; i < 20000 && !cnt[1]; i++) cnt[2]++; if (cnt[1]) return 0; cnt[0]++; } }
    o = argc > 1 ? fopen(argv[1], "w") : stdout; if (!o) return 99; cnt[0] = cnt[1] = 0;
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "RexTickHog"; c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA(&c);
    h = CreateWindowExA(0, "RexTickHog", "TICKHOG", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 300, 120, NULL, NULL, c.hInstance, NULL); win = h; dlg = argc > 2 && !strcmp(argv[2], "/D"); SetForegroundWindow(h); SetTimer(h, 2, 100, NULL);
    GetModuleFileNameA(NULL, me, MAX_PATH); wsprintfA(cl, strchr(me, 32) ? "\"%s\" /C" : "%s /C", me); memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    if (!CreateProcessA(NULL, cl, NULL, NULL, FALSE, DETACHED_PROCESS, NULL, NULL, &si, &pi)) return 98;
    for (k = 0; k < 300 && !cnt[0]; k++) pump(200);          /* (REX prepares it) */
    SetForegroundWindow(h); pump(1000); p0 = GetThreadPriority(GetCurrentThread());
    a = cnt[0]; pump(4000); a = cnt[0] - a;                                       /* the window idle */
    SetTimer(h, 1, 30, NULL); pump(2500); b = cnt[0]; ticks = 0; pump(8000); b = (cnt[0] - b) / 2; p1 = GetThreadPriority(GetCurrentThread());
    KillTimer(h, 1); pump(4000); p2 = GetThreadPriority(GetCurrentThread()); cnt[1] = 1;
    k = a ? b * 100 / a : 0; bad = k < 25 || p2 != p0 || ticks < 24;
    fprintf(o, "Windows %d.%d, %s\n  the other program alone %ld, beside the busy window %ld: %ld of 100  %s\n  ticks in 8 seconds %d; priority before %d, busy %d, afterwards %d  %s\n%d wrong\n", LOBYTE(LOWORD(v)), HIBYTE(LOWORD(v)), GetForegroundWindow() == h ? "in front" : "NOT in front", a, b, k, k < 25 ? "WRONG" : "right", ticks, p0, p1, p2, p2 != p0 || ticks < 24 ? "WRONG" : "right", (k < 25) + (p2 != p0 || ticks < 24));
    if (o != stdout) fclose(o); return bad;
}
