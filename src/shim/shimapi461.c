/*
 * shimapi461.c - RetroExtender shim, batch 461: a Gecko program's child process is on the line at once
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Firefox (seen with 115 ESR) gives each new process of web content ten seconds, from its start to the moment it opens the pipe to
 * the main process; there is no setting for it.  The child loads all of XUL.DLL (115 MB) before that.  On a slow machine, or a busy
 * one, the ten seconds pass; the main process closes the pipe, ends the child and shows an empty page or "Your tab just crashed",
 * for the New Tab page, for every address, and for the settings, which wait for the same (measured on Windows 2000: 12 s and more;
 * XP the same).
 *
 * The child has nothing to do but open that pipe, and can do so before it loads anything: its name is on the command line
 * (-contentproc --channel="PID.N.RANDOM\SECRET"; the pipe is \\.\pipe\chrome.PID.N.RANDOM without its last digit, which Gecko
 * cuts off on both sides).  Here it is opened when REXSHIM.DLL
 * starts, and handed over when the program asks for it.  What goes over the line, and who may be on it, stays as it was.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "../common/rexlegacy.h"
#undef CreateFileA
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
#define HOW461 (SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION | FILE_FLAG_OVERLAPPED)        /* as Gecko opens it (ipc_channel_win.cc) */
static HANDLE g_h461; static char g_n461[MAX_PATH];
/* DLL_PROCESS_ATTACH */
void rexsh_line_start(void)
{
    const char *c = GetCommandLineA(), *p; int i; HANDLE h; DWORD v = GetVersion();
    static const char pre[] = "\\\\.\\pipe\\chrome.";
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 6 || !c || !strstr(c, " -contentproc ") || (p = strstr(c, " --channel=")) == NULL) return;
    p += 11; if (*p == '"') p++;
    lstrcpyA(g_n461, pre); i = (int)sizeof pre - 1;
    while (((*p >= '0' && *p <= '9') || *p == '.') && i < MAX_PATH - 1) g_n461[i++] = *p++;
    g_n461[i] = 0;
    if (*p != '\\' || i < (int)sizeof pre + 4) { g_n461[0] = 0; return; }
    for (h = INVALID_HANDLE_VALUE, c = g_n461 + i, i--; ; i++) {
        char k = g_n461[i]; g_n461[i] = 0; h = CreateFileA(g_n461, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, HOW461, NULL);
        if (h != INVALID_HANDLE_VALUE || g_n461 + i >= c) break;
        g_n461[i] = k;
    }
    if (h != INVALID_HANDLE_VALUE) g_h461 = h;
    rexsh_trace("the pipe to the main process opened early", g_n461, (DWORD)(ULONG_PTR)h, h == INVALID_HANDLE_VALUE ? GetLastError() : 0);
}
/* CreateFile: is it that one?  (once; NULL: no) */
HANDLE rexsh_line_w(LPCWSTR n, DWORD acc, DWORD disp, DWORD fl)
{
    char a[MAX_PATH]; HANDLE h;
    if (!g_h461 || !n || acc != (GENERIC_READ | GENERIC_WRITE) || disp != OPEN_EXISTING || !(fl & FILE_FLAG_OVERLAPPED)) return NULL;
    if (!WideCharToMultiByte(CP_ACP, 0, n, -1, a, MAX_PATH, NULL, NULL) || lstrcmpiA(a, g_n461)) return NULL;
    h = (HANDLE)InterlockedExchange((LONG *)&g_h461, 0);
    if (h) { rexsh_trace("the pipe opened early is handed over", g_n461, (DWORD)(ULONG_PTR)h, 0); SetLastError(0); }
    return h;
}
