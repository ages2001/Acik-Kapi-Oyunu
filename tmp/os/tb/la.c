#include <windows.h>
/* LA.EXE program : starts it with REX's trace on, no window of its own */
int WINAPI WinMain(HINSTANCE a, HINSTANCE b, LPSTR c, int s)
{
    STARTUPINFO si; PROCESS_INFORMATION pi; (void)a; (void)b;
    memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = (WORD)s;
    SetEnvironmentVariable("REX_TRACE", "D:\\TR.TXT"); SetEnvironmentVariable("REX_TRACE_WIN", "1");
    if (!CreateProcess(NULL, c, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) MessageBox(NULL, c, "LA", 0);
    return 0;
}
