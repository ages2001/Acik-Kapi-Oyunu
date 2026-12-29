/*
 * kidshare.c - does a program in front leave its own helper processes their share of the processor?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   KIDSHARE [FILE]    a window in front sends itself messages and works at each (no timer, no WM_PAINT); the same program, started a second
 *                      time without a window, counts.  Browsers are made that way: the window's process, and others for the pages.
 *                      Windows NT 3.x gives the program in front a higher base priority; from NT 4.0 on it only gets longer turns.
 *   KIDSHARE FILE /R   as Chrome does it: the thread of the window one step higher, and a third process, one step higher too, that works as much
 *                      (it draws there); together they leave nothing to the one that counts.
 *   KIDSHARE FILE /O   the helper is a copy of the program under another name: such a one is not looked after.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static volatile LONG *cnt; static int busy;       /* cnt: 0 counted, 1 end, 2 -, 3 the third process works */
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_USER + 1 && busy) { DWORD t = GetTickCount(); while (GetTickCount() - t < 20) ; PostMessageA(h, WM_USER + 1, 0, 0); return 0; }
    return DefWindowProcA(h, m, w, l);
}
static void pump(DWORD ms) { MSG m; DWORD t = GetTickCount(); while (GetTickCount() - t < ms) { if (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); } else Sleep(10); } }
static int base(void) { typedef LONG (WINAPI *Q)(HANDLE, int, void *, ULONG, ULONG *); Q q = (Q)GetProcAddress(GetModuleHandleA("NTDLL.DLL"), "NtQueryInformationProcess"); LONG b[6]; ULONG n; return q && q(GetCurrentProcess(), 0, b, sizeof b, &n) >= 0 ? (int)b[3] : -1; }
int main(int argc, char **argv)
{
    HANDLE map = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, "RexKidShare"); FILE *o; WNDCLASSA c; HWND h, f; char me[MAX_PATH], ot[MAX_PATH], cl[MAX_PATH + 8]; STARTUPINFOA si; PROCESS_INFORMATION pi; LONG a, b; int k, b0, b1, bad, other, raise; DWORD v = GetVersion();
    cnt = (volatile LONG *)MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0); if (!cnt) return 97;
    if (argc > 1 && !strcmp(argv[1], "/C")) { DWORD i; for (;;) { for (i = 0; i < 20000 && !cnt[1]; i++) cnt[2]++; if (cnt[1]) return 0; cnt[0]++; } }
    if (argc > 1 && !strcmp(argv[1], "/D")) { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL); cnt[4] = 1; while (!cnt[1]) if (!cnt[3]) Sleep(10); return 0; }
    o = argc > 1 ? fopen(argv[1], "w") : stdout; if (!o) return 99; cnt[0] = cnt[1] = cnt[3] = cnt[4] = 0; raise = argc > 2 && !strcmp(argv[2], "/R"); other = argc > 2 && !strcmp(argv[2], "/O");
    memset(&c, 0, sizeof c); c.lpfnWndProc = wp; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "RexKidShare"; c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA(&c);
    h = CreateWindowExA(0, "RexKidShare", "KIDSHARE", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 300, 120, NULL, NULL, c.hInstance, NULL);
    GetModuleFileNameA(NULL, me, MAX_PATH); if (other) { lstrcpyA(ot, me); lstrcpyA(ot + lstrlenA(ot) - 4, "2.EXE"); CopyFileA(me, ot, FALSE); lstrcpyA(me, ot); }
    wsprintfA(cl, strchr(me, 32) ? "\"%s\" /C" : "%s /C", me); memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    if (!CreateProcessA(NULL, cl, NULL, NULL, FALSE, DETACHED_PROCESS, NULL, NULL, &si, &pi)) return 98;
    for (k = 0; k < 300 && !cnt[0]; k++) pump(200);          /* (REX prepares it) */
    if (raise) { wsprintfA(cl, strchr(me, 32) ? "\"%s\" /D" : "%s /D", me); if (!CreateProcessA(NULL, cl, NULL, NULL, FALSE, DETACHED_PROCESS, NULL, NULL, &si, &pi)) return 98; for (k = 0; k < 300 && !cnt[4]; k++) pump(200); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL); }
    f = GetDesktopWindow(); f = GetWindow(f, GW_CHILD); b0 = base(); SetForegroundWindow(h); pump(2000);
    a = cnt[0]; pump(4000); a = cnt[0] - a;                                       /* the window idle */
    busy = 1; cnt[3] = raise; PostMessageA(h, WM_USER + 1, 0, 0); pump(3000); b = cnt[0]; pump(8000); b = (cnt[0] - b) / 2; b1 = base(); k = GetForegroundWindow() == h; busy = 0; cnt[1] = 1;
    v = GetVersion(); bad = !a || b * 100 / a < (raise ? 15 : 30) || !k;
    fprintf(o, "Windows %d.%d, helper %s, window %s\n  base priority of the program: at first %d, in front and busy %d\n  the helper alone %ld, beside the busy window %ld: %ld of 100  %s\n%d wrong\n", LOBYTE(LOWORD(v)), HIBYTE(LOWORD(v)), other ? "under another name" : raise ? "of the same program, two threads above it" : "of the same program", k ? "in front" : "NOT IN FRONT", b0, b1, a, b, a ? b * 100 / a : 0, a && b * 100 / a >= (raise ? 15 : 30) ? "right" : "WRONG", bad);
    if (o != stdout) fclose(o); (void)f; return bad;
}
