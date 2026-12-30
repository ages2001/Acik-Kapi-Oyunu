/*
 * RetroExtender - REX64.EXE: which functions of this Windows RetroExtender's
 * own ones take the place of: the same tests REXLDR uses for 32-bit programs.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include <windows.h>
#include "rexuniapis.h"
#include "rexhost.h"
unsigned int r64_ver(void);                                     /* r64thk.c */
/* (Until 12/2026 only before Windows 2000: with RetroExtender's own in place 7-Zip's File Manager fell on XP.  The cause was numbers taken for
   addresses, num.txt; it no longer falls.)
   REX64_OWN=ab: only for functions whose first letter is a to b - to find out which one a program does not bear. */
int r64_lacks(const char *dll, const char *fn)
{
    static char b[4]; static int asked; if (!asked) { asked = 1; if (GetEnvironmentVariableA("REX64_OWN", b, 4) != 2) b[0] = 0; }
    if (!b[0] && LOWORD(r64_ver()) == 5 && !lstrcmpA(fn, "CreatePatternBrush")) return 1;       /* edit fields begin a pattern at their parent's corner before XP (shimapi331.c) */
    if (b[0] && ((fn[0] | 32) < b[0] || (fn[0] | 32) > b[1])) return 0;
    /* code pages: REXSHIM asks the system first and has tables for those that are not installed.  Seen on 98: no 20127 (ASCII), and MSVCRT did not start */
    if ((r64_ver() & 0xff) < 5) { static const char *const f[] = { "GetCPInfo", "GetCPInfoExA", "GetCPInfoExW", "IsValidCodePage", "MultiByteToWideChar", "WideCharToMultiByte" }; int i; for (i = 0; i < 6; i++) if (!lstrcmpA(fn, f[i])) return 1; }
    if ((r64_ver() & 0xff) < 5 && !lstrcmpA(fn, "DuplicateHandle")) return 1;       /* jobs are REXSHIM's there: it has to know every handle of one (shimapi40.c) */
    return rexh_lacks(dll, fn, 0);
}
int r64_stub9(const char *n, void *p) { return rexh_9x_stub(n, (FARPROC)p); }       /* a function of Windows 9x that says "not implemented" */
