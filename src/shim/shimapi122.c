/*
 * shimapi122.c - REXSHIM batch 122: lstrlen, lstrcpy, lstrcat with no string, on Windows NT 3.1
 * by ages2001
 *
 * On every later Windows a NULL is harmless here: lstrlen answers 0, lstrcpy
 * and lstrcat answer NULL (the functions catch the access violation).  NT
 * 3.1's lstrcpy and lstrcat catch nothing, and its lstrlen means to but does
 * not: the word that says "inside __try" is only written after the scan (KERNEL32
 * 7787f2d0 repnz scasb, 7787f2d4 mov dword ptr [ebp-10h],0).  Measured: the
 * InstallShield 5 set-up of the GTA 2 demo asks for the length of a NULL
 * (_WUTL951.DLL) and died there on NT 3.1.
 */
#include <windows.h>
#include "rex.h"
#define REXAPI
#define NONE(p) ((ULONG_PTR)(p) < 0x10000UL)     /* NULL, or an address no program has memory at */

REXAPI int WINAPI rex_lstrlenA(LPCSTR s) { LPCSTR p = s; if (NONE(s)) return 0; while (*p) p++; return (int)(p - s); }
REXAPI int WINAPI rex_lstrlenW(LPCWSTR s) { LPCWSTR p = s; if (NONE(s)) return 0; while (*p) p++; return (int)(p - s); }
REXAPI LPSTR WINAPI rex_lstrcpyA(LPSTR d, LPCSTR s) { LPSTR p = d; if (NONE(d) || NONE(s)) return NULL; while ((*p++ = *s++) != 0) {} return d; }
REXAPI LPWSTR WINAPI rex_lstrcpyW(LPWSTR d, LPCWSTR s) { LPWSTR p = d; if (NONE(d) || NONE(s)) return NULL; while ((*p++ = *s++) != 0) {} return d; }
REXAPI LPSTR WINAPI rex_lstrcatA(LPSTR d, LPCSTR s) { if (NONE(d) || NONE(s)) return NULL; rex_lstrcpyA(d + rex_lstrlenA(d), s); return d; }
REXAPI LPWSTR WINAPI rex_lstrcatW(LPWSTR d, LPCWSTR s) { if (NONE(d) || NONE(s)) return NULL; rex_lstrcpyW(d + rex_lstrlenW(d), s); return d; }

/* (rexh_str() in rexhost.h is the same test at install time) */
int rexsh_str_override(const char *name)
{
    static const char *const n[] = { "lstrlenA", "lstrlenW", "lstrcpyA", "lstrcpyW", "lstrcatA", "lstrcatW", "lstrlen", "lstrcpy", "lstrcat" }; int i; DWORD v = GetVersion();
    if (name[0] != 'l' || name[1] != 's' || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50) return 0;
    for (i = 0; i < 9; i++) if (!rexl_ncmp(name, n[i])) return 1;
    return 0;
}
