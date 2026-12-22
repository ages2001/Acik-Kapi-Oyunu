/*
 * shimapi123.c - REXSHIM batch 123: RegSetValueEx counts the end of a string, on Windows NT 3.x
 * by ages2001
 *
 * Many programs give RegSetValueEx the length of a string without its closing
 * zero.  Windows NT 4.0 and later store one character more when the one
 * behind the data is a zero (Wine and ReactOS do the same), Windows 95 takes
 * the string to its end.  NT 3.1 (ADVAPI32 77f73da0) and NT 3.51 (77e33fb7)
 * store what they were told, and whoever reads the value back gets a string
 * without an end.  Measured: the set-up of the GTA 2 demo stores its film
 * player that way, and the game then looked for "dmavideo.dlle" on NT 3.1.
 */
#include <windows.h>
#include "rex.h"
#define REXAPI

static int text123(DWORD t) { return t == REG_SZ || t == REG_EXPAND_SZ || t == REG_MULTI_SZ; }

REXAPI LONG WINAPI rex_RegSetValueExA(HKEY k, LPCSTR name, DWORD res, DWORD type, const BYTE *d, DWORD cb)
{
    if (text123(type) && d && cb && d[cb - 1] && !IsBadReadPtr(d + cb, 1) && !d[cb]) cb++;
    return RegSetValueExA(k, name, res, type, d, cb);
}
REXAPI LONG WINAPI rex_RegSetValueExW(HKEY k, LPCWSTR name, DWORD res, DWORD type, const BYTE *d, DWORD cb)
{
    const WCHAR *w = (const WCHAR *)d; DWORD n = cb / sizeof(WCHAR);
    if (text123(type) && d && n && !(cb & 1) && w[n - 1] && !IsBadReadPtr(w + n, sizeof(WCHAR)) && !w[n]) cb += sizeof(WCHAR);
    return RegSetValueExW(k, name, res, type, d, cb);
}

/* (rexh_regset() in rexhost.h is the same test at install time) */
int rexsh_regset_override(const char *name)
{
    DWORD v = GetVersion();
    if (name[0] != 'R' || name[3] != 'S' || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3) return 0;
    return !rexl_ncmp(name, "RegSetValueExA") || !rexl_ncmp(name, "RegSetValueExW");
}
