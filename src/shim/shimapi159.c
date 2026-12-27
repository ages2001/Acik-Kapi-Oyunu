/*
 * shimapi159.c - RetroExtender shim, batch 159: a program puts a Control
 *                Panel applet into the system folder of Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The Control Panel of NT 3.x loads every *.CPL of the system folder and is
 * not run through RetroExtender: an applet made for a later Windows only gave
 * a message there ("The dynamic link library msvcrt.dll could not be found",
 * ImDisk on NT 3.1).  REXLDR gives such a file a stand-in the system can load
 * (cpl_standins, src/cpl/rexcpl.c).  It looks at each start; so that the
 * Control Panel is right as soon as a setup is through, REXSHIM calls it when a
 * program has copied, moved or written a *.CPL there (REXLDR /CPL).
 * (An INF's files: shimapi98.c, REXLDR /SHADOW.)
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#define REXSH_NO_DEVPATH
#include "shimhost.h"
#include "../common/rexlegacy.h"

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static HANDLE volatile g_h159;                                 /* the one being written */

static int ours159(const WCHAR *p)
{
    WCHAR s[MAX_PATH]; int n = p ? lstrlenW(p) : 0, k, i; DWORD v;
    if (n < 5 || n >= MAX_PATH || p[n - 4] != '.' || (p[n - 3] | 32) != 'c' || (p[n - 2] | 32) != 'p' || (p[n - 1] | 32) != 'l') return 0;
    v = GetVersion();
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    k = (int)GetSystemDirectoryW(s, MAX_PATH);
    if (k <= 0 || k >= n) return 0;
    for (i = 0; i < k; i++) { WCHAR a = p[i] == '/' ? (WCHAR)'\\' : p[i], b = s[i]; if (a >= 'a' && a <= 'z') a -= 32; if (b >= 'a' && b <= 'z') b -= 32; if (a != b) return 0; }
    if (p[k] != '\\' && p[k] != '/') return 0;
    for (i = k + 1; i < n; i++) if (p[i] == '\\' || p[i] == '/') return 0;
    return 1;
}
static void run159(void)
{
    char ldr[MAX_PATH], cmd[MAX_PATH + 16]; STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD e = GetLastError();
    if (!GetEnvironmentVariableA("REX_LDR", ldr, MAX_PATH) || GetEnvironmentVariableA("REX_CPL", cmd, 4)) { SetLastError(e); return; }
    wsprintfA(cmd, "\"%s\" /CPL", ldr);
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (CreateProcessA(ldr, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) { WaitForSingleObject(pi.hProcess, INFINITE); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    rexsh_trace("a new Control Panel item: REXLDR /CPL", "", 0, 0);
    SetLastError(e);
}
/* p was copied or moved there */
void rexsh_cpl_put(const WCHAR *p) { if (ours159(p)) run159(); }
void rexsh_cpl_put_a(const char *p)
{
    WCHAR w[MAX_PATH]; int n = p ? lstrlenA(p) : 0;
    if (n > 4 && n < MAX_PATH && (p[n - 1] | 32) == 'l' && (p[n - 2] | 32) == 'p' && MultiByteToWideChar(CP_ACP, 0, p, -1, w, MAX_PATH)) rexsh_cpl_put(w);
}
/* h was opened on p to write a new file */
void rexsh_cpl_open(HANDLE h, const WCHAR *p) { if (h != INVALID_HANDLE_VALUE && ours159(p)) g_h159 = h; }
void rexsh_cpl_open_a(HANDLE h, const char *p)
{
    WCHAR w[MAX_PATH]; int n = p ? lstrlenA(p) : 0;
    if (n > 4 && n < MAX_PATH && (p[n - 1] | 32) == 'l' && (p[n - 2] | 32) == 'p' && MultiByteToWideChar(CP_ACP, 0, p, -1, w, MAX_PATH)) rexsh_cpl_open(h, w);
}
int rexsh_cpl_closing(HANDLE h) { if (!h || h != g_h159) return 0; g_h159 = NULL; return 1; }
void rexsh_cpl_closed(void) { run159(); }
