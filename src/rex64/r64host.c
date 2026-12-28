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
/* (REX64_OWN=ab: only for functions whose first letter is a to b - to find out which one a program does not bear.) */
int r64_lacks(const char *dll, const char *fn)
{
    static char b[4]; static int asked; if (!asked) { asked = 1; if (GetEnvironmentVariableA("REX64_OWN", b, 4) != 2) b[0] = 0; }
    if (b[0] && ((fn[0] | 32) < b[0] || (fn[0] | 32) > b[1])) return 0;
    return rexh_lacks(dll, fn, 0);
}
