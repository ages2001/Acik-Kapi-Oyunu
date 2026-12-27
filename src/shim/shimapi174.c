/*
 * shimapi174.c - RetroExtender shim, batch 174: what the print spooler answers
 *                when it fails, on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The Enum... and Get... functions of WINSPOOL say how large the buffer has to
 * be.  When NT 3.1's spooler fails for another reason - an environment it does
 * not know, a level, a name - that number is whatever lay in its memory, and
 * the number of entries too.  Later systems leave zeros.  Programs ask with an
 * empty buffer first and allocate what comes back: the custom action that
 * installs OneNote's printer (Office 2007's last package) asked for the drivers
 * of the environment "all", got 7FFEA000h bytes and ended with "bad allocation"
 * (measured on NT 3.1: "MSIEXEC.EXE - Application Error").
 *
 * "all" means the drivers of every kind of computer (Windows 2000).  NT 3.x
 * is asked for those of this one.
 */
#include <windows.h>
#include <winspool.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

static FARPROC spool174(FARPROC *f, const char *name)
{
    if (!*f) { HMODULE m = LoadLibraryA("WINSPOOL.DRV"); *f = m ? GetProcAddress(m, name) : NULL; if (!*f) SetLastError(ERROR_CALL_NOT_IMPLEMENTED); }
    return *f;
}
/* the numbers of an answer: right after a success or "buffer too small", else 0 */
static BOOL said174(BOOL r, DWORD *need, DWORD nd, DWORD *cnt, DWORD c)
{
    DWORD e = GetLastError();
    if (!r && e != ERROR_INSUFFICIENT_BUFFER && e != ERROR_MORE_DATA) nd = c = 0;
    if (!r) c = 0;
    if (need) *need = nd;
    if (cnt) *cnt = c;
    SetLastError(e);
    return r;
}
static int alla174(const char *e) { return e && (e[0] | 32) == 'a' && (e[1] | 32) == 'l' && (e[2] | 32) == 'l' && !e[3]; }
static int allw174(const WCHAR *e) { return e && (e[0] | 32) == 'a' && (e[1] | 32) == 'l' && (e[2] | 32) == 'l' && !e[3]; }

REXAPI BOOL WINAPI rex_EnumPrinterDriversW(LPWSTR s, LPWSTR env, DWORD level, LPBYTE b, DWORD cb, LPDWORD need, LPDWORD n)
{
    typedef BOOL (WINAPI *P)(LPWSTR, LPWSTR, DWORD, LPBYTE, DWORD, LPDWORD, LPDWORD); static FARPROC f; DWORD nd = 0, c = 0;
    if (!spool174(&f, "EnumPrinterDriversW")) return FALSE;
    return said174(((P)f)(s, allw174(env) ? NULL : env, level, b, cb, &nd, &c), need, nd, n, c);
}
REXAPI BOOL WINAPI rex_EnumPrinterDriversA(LPSTR s, LPSTR env, DWORD level, LPBYTE b, DWORD cb, LPDWORD need, LPDWORD n)
{
    typedef BOOL (WINAPI *P)(LPSTR, LPSTR, DWORD, LPBYTE, DWORD, LPDWORD, LPDWORD); static FARPROC f; DWORD nd = 0, c = 0;
    if (!spool174(&f, "EnumPrinterDriversA")) return FALSE;
    return said174(((P)f)(s, alla174(env) ? NULL : env, level, b, cb, &nd, &c), need, nd, n, c);
}
/* the others: their own parameters first, then buffer, its size, what is needed, how many */
#define ENUM174(name, params, args) REXAPI BOOL WINAPI rex_##name params \
{ typedef BOOL (WINAPI *P) params; static FARPROC f; DWORD nd = 0, c = 0; if (!spool174(&f, #name)) return FALSE; return said174(((P)f) args, need, nd, n, c); }
#define GET174(name, params, args) REXAPI BOOL WINAPI rex_##name params \
{ typedef BOOL (WINAPI *P) params; static FARPROC f; DWORD nd = 0; if (!spool174(&f, #name)) return FALSE; return said174(((P)f) args, need, nd, NULL, 0); }
ENUM174(EnumPrintersW, (DWORD fl, LPWSTR s, DWORD level, LPBYTE b, DWORD cb, LPDWORD need, LPDWORD n), (fl, s, level, b, cb, &nd, &c))
ENUM174(EnumPrintersA, (DWORD fl, LPSTR s, DWORD level, LPBYTE b, DWORD cb, LPDWORD need, LPDWORD n), (fl, s, level, b, cb, &nd, &c))
ENUM174(EnumPortsW, (LPWSTR s, DWORD level, LPBYTE b, DWORD cb, LPDWORD need, LPDWORD n), (s, level, b, cb, &nd, &c))
ENUM174(EnumPortsA, (LPSTR s, DWORD level, LPBYTE b, DWORD cb, LPDWORD need, LPDWORD n), (s, level, b, cb, &nd, &c))
ENUM174(EnumMonitorsW, (LPWSTR s, DWORD level, LPBYTE b, DWORD cb, LPDWORD need, LPDWORD n), (s, level, b, cb, &nd, &c))
ENUM174(EnumMonitorsA, (LPSTR s, DWORD level, LPBYTE b, DWORD cb, LPDWORD need, LPDWORD n), (s, level, b, cb, &nd, &c))
ENUM174(EnumPrintProcessorsW, (LPWSTR s, LPWSTR env, DWORD level, LPBYTE b, DWORD cb, LPDWORD need, LPDWORD n), (s, env, level, b, cb, &nd, &c))
ENUM174(EnumPrintProcessorsA, (LPSTR s, LPSTR env, DWORD level, LPBYTE b, DWORD cb, LPDWORD need, LPDWORD n), (s, env, level, b, cb, &nd, &c))
ENUM174(EnumFormsW, (HANDLE h, DWORD level, LPBYTE b, DWORD cb, LPDWORD need, LPDWORD n), (h, level, b, cb, &nd, &c))
ENUM174(EnumFormsA, (HANDLE h, DWORD level, LPBYTE b, DWORD cb, LPDWORD need, LPDWORD n), (h, level, b, cb, &nd, &c))
GET174(GetPrinterW, (HANDLE h, DWORD level, LPBYTE b, DWORD cb, LPDWORD need), (h, level, b, cb, &nd))
GET174(GetPrinterA, (HANDLE h, DWORD level, LPBYTE b, DWORD cb, LPDWORD need), (h, level, b, cb, &nd))
GET174(GetPrinterDriverW, (HANDLE h, LPWSTR env, DWORD level, LPBYTE b, DWORD cb, LPDWORD need), (h, env, level, b, cb, &nd))
GET174(GetPrinterDriverA, (HANDLE h, LPSTR env, DWORD level, LPBYTE b, DWORD cb, LPDWORD need), (h, env, level, b, cb, &nd))
GET174(GetPrinterDriverDirectoryW, (LPWSTR s, LPWSTR env, DWORD level, LPBYTE b, DWORD cb, LPDWORD need), (s, env, level, b, cb, &nd))
GET174(GetPrinterDriverDirectoryA, (LPSTR s, LPSTR env, DWORD level, LPBYTE b, DWORD cb, LPDWORD need), (s, env, level, b, cb, &nd))
GET174(GetPrintProcessorDirectoryW, (LPWSTR s, LPWSTR env, DWORD level, LPBYTE b, DWORD cb, LPDWORD need), (s, env, level, b, cb, &nd))
GET174(GetPrintProcessorDirectoryA, (LPSTR s, LPSTR env, DWORD level, LPBYTE b, DWORD cb, LPDWORD need), (s, env, level, b, cb, &nd))
