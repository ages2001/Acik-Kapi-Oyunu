/* nwc.c - NWC (console program) shows a window; NWCP (windowed) starts it with CREATE_NO_WINDOW (test tool of the games worker) */
#include <windows.h>
#include <stdio.h>
#include <string.h>
int main(int ac, char **av)
{
    char me[MAX_PATH]; GetModuleFileNameA(NULL, me, MAX_PATH);
    if (strstr(me, "NWCP")) { STARTUPINFOA si; PROCESS_INFORMATION pi; char c[] = "D:\\JT\\NWC.EXE x"; memset(&si, 0, sizeof si); si.cb = sizeof si; CreateProcessA(NULL, c, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi); return 0; }
    { MSG m; HWND w = CreateWindowExA(0, "STATIC", "window of a console program", WS_OVERLAPPEDWINDOW, 100, 100, 400, 200, NULL, NULL, GetModuleHandleA(NULL), NULL); BOOL b = ShowWindow(w, SW_SHOWNORMAL); FILE *o = fopen("D:\\NWC.TXT", "w"); fprintf(o, "visible %d (was %d)\n", IsWindowVisible(w), b); fclose(o); SetTimer(w, 1, 15000, NULL); while (GetMessageA(&m, NULL, 0, 0) && m.message != WM_TIMER) { TranslateMessage(&m); DispatchMessageA(&m); } }
    return 0;
}
