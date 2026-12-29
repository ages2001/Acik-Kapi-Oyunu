/*
 * rexbat.h - does a batch file need a command interpreter later than Windows
 *            NT 4.0's?
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * CMD.EXE of NT 4.0 runs most scripts of today, but not all of them, and what it
 * does not know it passes over without a word or ends the script with.  Measured
 * on NT 4.0 SP1, each by itself (what Windows 2000 and later do):
 *   %~1 %%~a            empty (the argument without its quotation marks)
 *   %~z1 %~s1 ...       error or empty (from the letters only f d p n x are known)
 *   %V:~-3% %V:~0,-2%   empty, or the whole value
 *   SET /P, FOR /F "usebackq", EXIT /B, COPY /Y, SETLOCAL ENABLEDELAYEDEXPANSION
 *   %CD% %DATE% %TIME% %RANDOM%    empty
 * ImDisk's uninstaller counted a disk that was not there for that reason ("%~1").
 * A script with one of these is given to RetroExtender's interpreter
 * (CMD\RXCMD.EXE), every other one stays with the system's.  A word in a comment
 * counts, too: that costs nothing.
 */
#ifndef REXBAT_H
#define REXBAT_H
#include <windows.h>

static int bat_word(const char *p, const char *w)       /* does p begin with w (lower case)?  A blank in w: one or more */
{
    for (; *w; w++) {
        if (*w == ' ') { if (*p != ' ' && *p != '\t') return 0; while (*p == ' ' || *p == '\t') p++; }
        else if ((*p >= 'A' && *p <= 'Z' ? *p + 32 : *p) != *w) return 0; else p++;
    }
    return 1;
}
static int bat_newer_text(const char *t)
{
    static const char *const W[] = { "set /p", "usebackq", "exit /b", "copy /y", "enabledelayedexpansion", "%cd%", "%date%", "%time%", "%random%", "%cd:", "%date:", "%time:" };
    const char *p, *q; int i, k;
    for (p = t; *p; p++) {
        if (p[0] == '%' && p[1] == '~') {                /* %~1, %~dp0, %%~nxa */
            int twice = p > t && p[-1] == '%';
            for (k = 0, q = p + 2; (*q | 32) >= 'a' && (*q | 32) <= 'z'; q++) k++;
            if (twice) k--;                              /* (the last letter is the variable) */
            else if (*q < '0' || *q > '9') continue;     /* no argument */
            if (k <= 0) return 1;
            for (q = p + 2; k > 0; k--, q++) { int c = *q | 32; if (c != 'f' && c != 'd' && c != 'p' && c != 'n' && c != 'x') return 1; }
        } else if (p[0] == ':' && p[1] == '~') {
            for (q = p + 2; *q == '-' || *q == ',' || *q == ' ' || (*q >= '0' && *q <= '9'); q++) if (*q == '-') return 1;
        } else {
            int c = *p | 32;
            if (c == 's' || c == 'u' || c == 'e' || c == 'c' || *p == '%') for (i = 0; i < (int)(sizeof W / sizeof W[0]); i++) if (bat_word(p, W[i])) return 1;
        }
    }
    return 0;
}
/* 1: this file is one for the later interpreter (its first 128 KB are looked at) */
static int bat_newer(const char *file)
{
    HANDLE h = CreateFileA(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL); DWORD n = 0; char *b; int r = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    b = (char *)HeapAlloc(GetProcessHeap(), 0, 0x20001);
    if (b) { if (ReadFile(h, b, 0x20000, &n, NULL)) { DWORD i; b[n] = 0; for (i = 0; i < n; i++) if (!b[i]) b[i] = ' '; r = bat_newer_text(b); } HeapFree(GetProcessHeap(), 0, b); }
    CloseHandle(h);
    return r;
}
#endif /* REXBAT_H */
