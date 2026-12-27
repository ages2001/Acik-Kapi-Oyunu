/*
 * shimapi64.c - RetroExtender shim, batch 64: rights that older systems do not know
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   ntdll     NtOpenProcessToken NtOpenThreadToken
 *
 * TOKEN_ALL_ACCESS has one right more since Windows 2000 (TOKEN_ADJUST_SESSIONID,
 * 100h; the constant grew from F00FFh to F01FFh).  A program built since then
 * asks for it, and Windows NT 3.1 to 4.0 refuse the whole request with
 * ERROR_ACCESS_DENIED: the right does not exist there (measured on NT 3.1 with
 * src/test/dvtest.c).  It is taken out of the request; nobody can use it on a
 * system without sessions.  OpenProcessToken, OpenThreadToken: shimapi48.c;
 * DuplicateTokenEx, NtOpen...TokenEx: shimapi231.c, shimapi206.c.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif
DWORD rexsh_token_rights(DWORD acc)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 5 ? acc & ~0x100UL : acc;
}
REXAPI LONG WINAPI rex_NtOpenProcessToken(HANDLE p, DWORD acc, PHANDLE t)
{
    typedef LONG (WINAPI *P)(HANDLE, DWORD, PHANDLE); P f = (P)rexl_proc("NTDLL.DLL", "NtOpenProcessToken");
    if (f) return f(p, rexsh_token_rights(acc), t);
    if (t) *t = NULL;                            /* Windows 95/98/ME have none */
    return (LONG)0xC0000002L;
}
REXAPI LONG WINAPI rex_NtOpenThreadToken(HANDLE th, DWORD acc, BOOLEAN self, PHANDLE t)
{
    typedef LONG (WINAPI *P)(HANDLE, DWORD, BOOLEAN, PHANDLE); P f = (P)rexl_proc("NTDLL.DLL", "NtOpenThreadToken");
    if (f) return f(th, rexsh_token_rights(acc), self, t);
    if (t) *t = NULL;
    return (LONG)0xC000007CL;                    /* STATUS_NO_TOKEN */
}
