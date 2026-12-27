/*
 * rexlog.c - lightweight logging
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Uses the raw Win32 file API (not the CRT) so it is safe to call from the
 * injected core early during process start, before the CRT is initialised.
 */
#include <windows.h>
#include <stdarg.h>
#include "rexlog.h"

static HANDLE g_log  = INVALID_HANDLE_VALUE;
static char   g_tag[16] = "REX";

void rex_log_open(const char *path, const char *tag)
{
    if (tag) {
        int i = 0;
        for (; i < (int)sizeof(g_tag) - 1 && tag[i]; i++) g_tag[i] = tag[i];
        g_tag[i] = '\0';
    }
    if (path) {
        g_log = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                            OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (g_log != INVALID_HANDLE_VALUE)
            SetFilePointer(g_log, 0, NULL, FILE_END);
    }
}

void rex_log_close(void)
{
    if (g_log != INVALID_HANDLE_VALUE) {
        CloseHandle(g_log);
        g_log = INVALID_HANDLE_VALUE;
    }
}

void rex_logf(const char *fmt, ...)
{
    char      line[1024];
    char      body[900];
    va_list   ap;
    int       n;
    DWORD     wrote;

    va_start(ap, fmt);
    wvsprintfA(body, fmt, ap);          /* no float, but safe pre-CRT         */
    va_end(ap);

    n = wsprintfA(line, "[%s] %s\r\n", g_tag, body);

    OutputDebugStringA(line);
    if (g_log != INVALID_HANDLE_VALUE)
        WriteFile(g_log, line, (DWORD)n, &wrote, NULL);
}
