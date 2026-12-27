/*
 * unitrace.h - one line in the trace file (REX_TRACE=file), for DLLs that have
 * no trace of their own
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The same form as REXCORE's and REXSHIM's lines:
 *   [tick pid tid] what detail a=... b=... err=...
 * Nothing happens without the variable; the last error stays as it was.
 */
#ifndef UNITRACE_H
#define UNITRACE_H

#include <windows.h>

static void rex_note(const char *what, const char *detail, DWORD a, DWORD b)
{
    static int on = -1; static char path[MAX_PATH];
    char line[400]; HANDLE h; DWORD n, err = GetLastError();
    if (on < 0) on = GetEnvironmentVariableA("REX_TRACE", path, sizeof path) > 0;
    if (on) {
        wsprintfA(line, "[%lu pid %lu tid %lu] %s %.200s a=%08lx b=%08lx err=%lu\r\n", GetTickCount(), GetCurrentProcessId(), GetCurrentThreadId(), what, detail ? detail : "", a, b, err);
        h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE) { SetFilePointer(h, 0, NULL, FILE_END); WriteFile(h, line, (DWORD)lstrlenA(line), &n, NULL); CloseHandle(h); }
    }
    SetLastError(err);
}
#endif
