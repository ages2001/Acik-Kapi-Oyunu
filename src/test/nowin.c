/* nowin.c - RetroExtender (REX) by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
 * CREATE_NO_WINDOW: a console program started with it has a console (its output
 * goes into the pipe, CONOUT$ opens) and no window on the screen; one without
 * the flag has one; a window program is shown as ever.  Run it through REXLDR. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
static int bad, seen, all; static char own[MAX_PATH]; static const char *want;
static void is(const char *what, int ok, DWORD v) { if (!ok) bad++; printf("  %-60s %8lx  %s\n", what, v, ok ? "right" : "WRONG"); fflush(stdout); }
static BOOL CALLBACK each(HWND w, LPARAM l) { char t[300]; (void)l; if (GetWindowTextA(w, t, sizeof t) && strstr(t, want)) { all++; if (IsWindowVisible(w)) seen++; } return TRUE; }
static void look(const char *t) { want = t; all = seen = 0; EnumWindows((WNDENUMPROC)each, 0); }
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM b) { if (m == WM_TIMER) DestroyWindow(w); if (m == WM_DESTROY) PostQuitMessage(0); return DefWindowProcA(w, m, a, b); }
static int child(void)
{
    HANDLE h = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); DWORD n;
    SetConsoleTitleA("NoWinChild"); printf("child: CONOUT$ %s, console %s\n", h != INVALID_HANDLE_VALUE ? "opens" : "fails", h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &n) ? "there" : "missing"); fflush(stdout); Sleep(4000); return 7;
}
static void start(const char *what, const char *arg, DWORD fl, int wide, int console, int vis)
{
    HANDLE r, w, i; SECURITY_ATTRIBUTES sa; STARTUPINFOA si; STARTUPINFOW sw; PROCESS_INFORMATION pi; char c[400], o[300]; WCHAR wc[400]; DWORD n = 0, x = 0; BOOL ok; int k;
    printf(" %s\n", what); sa.nLength = sizeof sa; sa.lpSecurityDescriptor = NULL; sa.bInheritHandle = TRUE; CreatePipe(&r, &w, &sa, 0); DuplicateHandle(GetCurrentProcess(), r, GetCurrentProcess(), &i, 0, FALSE, DUPLICATE_SAME_ACCESS); CloseHandle(r);
    memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW; si.wShowWindow = SW_SHOWDEFAULT; si.hStdOutput = si.hStdError = w; memcpy(&sw, &si, sizeof sw); sprintf(c, "\"%s\" %s", own, arg);
    MultiByteToWideChar(CP_ACP, 0, c, -1, wc, 400); ok = wide ? CreateProcessW(NULL, wc, NULL, NULL, TRUE, fl, NULL, NULL, &sw, &pi) : CreateProcessA(NULL, c, NULL, NULL, TRUE, fl, NULL, NULL, &si, &pi); is("started", ok, GetLastError()); CloseHandle(w); if (!ok) return;
    for (k = 0; k < 12; k++) { Sleep(250); look("NoWinChild"); if (all && k > 4) break; }
    is(vis ? "its window is on the screen" : "no window on the screen", vis ? seen > 0 : seen == 0, (DWORD)(all * 16 + seen));
    if (console) { ok = ReadFile(i, o, sizeof o - 1, &n, NULL); o[ok ? n : 0] = 0; printf("    %s", o); is("its output arrives, with a console", strstr(o, "opens, console there") != NULL, n); }
    WaitForSingleObject(pi.hProcess, 15000); GetExitCodeProcess(pi.hProcess, &x); is("its result", x == 7, x); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); CloseHandle(i);
}
int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "child")) return child();
    GetModuleFileNameA(NULL, own, sizeof own);
    start("console program, CREATE_NO_WINDOW, CreateProcessA", "child", 0x08000000, 0, 1, 0); start("the same, CreateProcessW", "child", 0x08000000, 1, 1, 0); start("CREATE_NEW_CONSOLE goes before it", "child", 0x08000000 | CREATE_NEW_CONSOLE, 1, 1, 1);
    {   /* a window program: its window is shown */
        char g[MAX_PATH]; STARTUPINFOA si; PROCESS_INFORMATION pi; int k; GetWindowsDirectoryA(g, sizeof g); strcat(g, "\\SYSTEM32\\CLOCK.EXE"); if (GetFileAttributesA(g) == 0xFFFFFFFFUL) { GetWindowsDirectoryA(g, sizeof g); strcat(g, "\\NOTEPAD.EXE"); }
        printf(" a window program: %s\n", g); memset(&si, 0, sizeof si); si.cb = sizeof si; is("started", CreateProcessA(NULL, g, NULL, NULL, FALSE, 0x08000000, NULL, NULL, &si, &pi), GetLastError()); WaitForInputIdle(pi.hProcess, 5000);
        for (k = 0; k < 20; k++) { Sleep(250); look(strstr(g, "CLOCK") ? "Clock" : "Notepad"); if (seen) break; } is("its window is on the screen", seen > 0, (DWORD)seen); TerminateProcess(pi.hProcess, 0); CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    }
    printf("%d wrong\n", bad); fflush(stdout); return bad;
}
