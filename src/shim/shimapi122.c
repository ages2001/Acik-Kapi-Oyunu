/*
 * shimapi122.c - REXSHIM batch 122: lstrlen, lstrcpy, lstrcat with no string, on Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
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

/* memory that is not there: 0 or NULL, as the later systems' own handler
 * answers (Wine's thread test asks for the length at DEADBEEFh) */
/* (Open Watcom's function with _try saves EBX, ESI and EDI only if it changes
 * them itself.  An exception inside a function it calls leaves that one's
 * values there, and the caller of ours goes on with them: seen in Wine's thread
 * test.  This pragma, no code, says that all three change.) */
#if defined(__WATCOMC__) && !defined(_WIN64)
void allregs122(void);
#pragma aux allregs122 = __parm [] __modify [__ebx __esi __edi];
#define TRY122(what, bad) _try { allregs122(); what; } _except (EXCEPTION_EXECUTE_HANDLER) { return bad; }
#else
#define TRY122(what, bad) what;
#endif
static int lena(LPCSTR s) { LPCSTR p = s; while (*p) p++; return (int)(p - s); }
static int lenw(LPCWSTR s) { LPCWSTR p = s; while (*p) p++; return (int)(p - s); }
static void cpya(LPSTR p, LPCSTR s) { while ((*p++ = *s++) != 0) {} }
static void cpyw(LPWSTR p, LPCWSTR s) { while ((*p++ = *s++) != 0) {} }
REXAPI int WINAPI rex_lstrlenA(LPCSTR s) { int n = 0; if (NONE(s)) return 0; TRY122(n = lena(s), 0) return n; }
REXAPI int WINAPI rex_lstrlenW(LPCWSTR s) { int n = 0; if (NONE(s)) return 0; TRY122(n = lenw(s), 0) return n; }
REXAPI LPSTR WINAPI rex_lstrcpyA(LPSTR d, LPCSTR s) { if (NONE(d) || NONE(s)) return NULL; TRY122(cpya(d, s), NULL) return d; }
REXAPI LPWSTR WINAPI rex_lstrcpyW(LPWSTR d, LPCWSTR s) { if (NONE(d) || NONE(s)) return NULL; TRY122(cpyw(d, s), NULL) return d; }
REXAPI LPSTR WINAPI rex_lstrcatA(LPSTR d, LPCSTR s) { if (NONE(d) || NONE(s)) return NULL; TRY122(cpya(d + lena(d), s), NULL) return d; }
REXAPI LPWSTR WINAPI rex_lstrcatW(LPWSTR d, LPCWSTR s) { if (NONE(d) || NONE(s)) return NULL; TRY122(cpyw(d + lenw(d), s), NULL) return d; }

/* (rexh_str() in rexhost.h is the same test at install time) */
int rexsh_str_override(const char *name)
{
    static const char *const n[] = { "lstrlenA", "lstrlenW", "lstrcpyA", "lstrcpyW", "lstrcatA", "lstrcatW", "lstrlen", "lstrcpy", "lstrcat" }; int i; DWORD v = GetVersion();
    if (name[0] != 'l' || name[1] != 's' || (v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || HIBYTE(LOWORD(v)) >= 50) return 0;
    for (i = 0; i < 9; i++) if (!rexl_ncmp(name, n[i])) return 1;
    return 0;
}
