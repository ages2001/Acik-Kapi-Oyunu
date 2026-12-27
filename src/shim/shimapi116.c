/*
 * shimapi116.c - RetroExtender shim: the registry of "another" computer that
 *                is this one
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * RegConnectRegistryA/W with a name that means the computer itself (NULL, ".",
 * "\\.", its own name): programs written for several computers ask for their
 * own registry that way - the performance counters and event logs of the .NET
 * Framework do, with "." (System.Data's SqlConnection could not be made on
 * Windows NT 3.1: "The RPC server is unavailable", 1722).  Windows 2000 and
 * later go through the winreg pipe and end at the same keys.  Here the key is
 * opened directly on every system before that; Windows 95 and 98 need no
 * remote registry service for it either.  Other computers: the system's.
 *
 * Without any name the call is another way to open a predefined key, the
 * user's own too: ePSXe 2.0.5 reads and stores all its settings through
 * RegConnectRegistryA(NULL, HKEY_CURRENT_USER).  Refused here, they were lost
 * and its processor's speed was whatever lay on the stack: a black picture.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);        /* shimapi25.c */

static FARPROC g116(const char *n) { HMODULE m = GetModuleHandleA("ADVAPI32.DLL"); if (!m) m = LoadLibraryA("ADVAPI32.DLL"); return m ? GetProcAddress(m, n) : NULL; }
int rexsh_regcon_override(const char *name)      /* (rexhost.h rexh_regcon: the same question at install time) */
{
    DWORD v = GetVersion();
    if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) >= 5) return 0;
    return !rexl_ncmp(name, "RegConnectRegistryA") || !rexl_ncmp(name, "RegConnectRegistryW");
}
static int here116(const char *m)
{
    char own[MAX_COMPUTERNAME_LENGTH + 2]; DWORD n = sizeof own;
    if (!m || !m[0]) return 1;
    if (m[0] == '\\' && m[1] == '\\') m += 2;
    if (m[0] == '.' && !m[1]) return 1;
    return GetComputerNameA(own, &n) && !lstrcmpiA(own, m);
}
static LONG local116(HKEY k, PHKEY out, int named)
{
    LONG r;
    if (!out) return ERROR_INVALID_PARAMETER;
    if (k == HKEY_PERFORMANCE_DATA) { *out = k; return ERROR_SUCCESS; }
    if (k != HKEY_LOCAL_MACHINE && k != HKEY_USERS && (named || (k != HKEY_CURRENT_USER && k != HKEY_CLASSES_ROOT))) return ERROR_INVALID_HANDLE;       /* (what the system takes) */
    r = RegOpenKeyExA(k, "", 0, MAXIMUM_ALLOWED, out);
    if (r != ERROR_SUCCESS) r = RegOpenKeyExA(k, "", 0, KEY_READ, out);
    rexsh_trace("RegConnectRegistry: this computer", "", (DWORD)(ULONG_PTR)k, (DWORD)r);
    return r;
}
REXAPI LONG WINAPI rex_RegConnectRegistryA(LPCSTR m, HKEY k, PHKEY out)
{
    typedef LONG (WINAPI *P)(LPCSTR, HKEY, PHKEY); P f;
    if (here116(m)) return local116(k, out, m != NULL);
    f = (P)g116("RegConnectRegistryA");
    return f ? f(m, k, out) : ERROR_CALL_NOT_IMPLEMENTED;
}
REXAPI LONG WINAPI rex_RegConnectRegistryW(LPCWSTR m, HKEY k, PHKEY out)
{
    typedef LONG (WINAPI *P)(LPCWSTR, HKEY, PHKEY); P f; char a[MAX_PATH];
    a[0] = 0;
    if (m && !WideCharToMultiByte(CP_ACP, 0, m, -1, a, sizeof a, NULL, NULL)) return ERROR_BAD_NETPATH;
    if (here116(m ? a : NULL)) return local116(k, out, m != NULL);
    if (GetVersion() & 0x80000000UL) return rex_RegConnectRegistryA(m ? a : NULL, k, out);
    f = (P)g116("RegConnectRegistryW");
    return f ? f(m, k, out) : ERROR_CALL_NOT_IMPLEMENTED;
}
