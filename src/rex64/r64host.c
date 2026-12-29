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
/* Before Windows 2000 only: from then on Windows' own functions are right for x64 programs, and with RetroExtender's in their place (made
   for 32-bit programs: FindFirstFile, LoadIcon, CopyImage ...) 7-Zip's File Manager fell on XP - a wild jump, cause not found yet.
   A function Windows does not have still comes from REXSHIM (r64thk.c).
   (REX64_OWN=ab, on every Windows: only for functions whose first letter is a to b - to find out which one a program does not bear.) */
int r64_lacks(const char *dll, const char *fn)
{
    static char b[4]; static int asked; if (!asked) { asked = 1; if (GetEnvironmentVariableA("REX64_OWN", b, 4) != 2) b[0] = 0; }
    if (!b[0] && LOWORD(r64_ver()) == 5) return rexh_img(fn) || !lstrcmpA(fn, "CreatePatternBrush");         /* (the brush: edit fields begin a pattern at their parent's corner before XP, shimapi331.c)  Windows 2000 draws icons without their alpha channel (CrystalDiskInfo's marks stood on black squares); XP does it itself */
    if (!b[0] && (r64_ver() & 0xff) >= 5) return 0;
    if (b[0] && ((fn[0] | 32) < b[0] || (fn[0] | 32) > b[1])) return 0;
    /* code pages: REXSHIM asks the system first and has tables for those that are not installed.  Seen on 98: no 20127 (ASCII), and MSVCRT did not start */
    if ((r64_ver() & 0xff) < 5) { static const char *const f[] = { "GetCPInfo", "GetCPInfoExA", "GetCPInfoExW", "IsValidCodePage", "MultiByteToWideChar", "WideCharToMultiByte" }; int i; for (i = 0; i < 6; i++) if (!lstrcmpA(fn, f[i])) return 1; }
    return rexh_lacks(dll, fn, 0);
}
int r64_stub9(const char *n, void *p) { return rexh_9x_stub(n, (FARPROC)p); }       /* a function of Windows 9x that says "not implemented" */
