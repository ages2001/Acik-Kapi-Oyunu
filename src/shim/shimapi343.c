/*
 * shimapi343.c - RetroExtender shim, batch 343: a string of the resources by its address
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * LoadStringW with no room (a length of 0) gives a pointer to the string where it
 * lies in the resources and its length.  Windows NT 3.1 answers 0 and leaves the
 * pointer unset (measured, LoadStringW with string 7 of the test program: 0; with
 * room for 40: 11).  Windows Installer's own messages are read that way: every line
 * of its log was "1: InstallFiles 2: 1" and message boxes had no text.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#define REXAPI

REXAPI int WINAPI rex_LoadStringW(HINSTANCE inst, UINT id, LPWSTR buf, int cch)
{
    HRSRC r; const WCHAR *p, *e; int i, n;
    if (cch || !buf || (n = LoadStringW(inst, id, buf, cch)) != 0) return cch || !buf ? LoadStringW(inst, id, buf, cch) : n;
    if (HIWORD(id) == 0xFFFF) id = (UINT)-(int)id;
    r = FindResourceA(inst, (LPCSTR)(ULONG_PTR)((LOWORD(id) >> 4) + 1), (LPCSTR)RT_STRING);
    p = r ? (const WCHAR *)LockResource(LoadResource(inst, r)) : NULL;
    if (!p) return 0;
    e = p + SizeofResource(inst, r) / sizeof(WCHAR);
    for (i = (int)(id & 15); i && p < e; i--) p += *p + 1;
    if (p >= e || !*p || p + 1 + *p > e) return 0;
    *(const WCHAR **)buf = p + 1;
    return *p;
}
