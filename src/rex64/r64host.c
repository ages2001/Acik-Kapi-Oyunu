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
int r64_lacks(const char *dll, const char *fn) { static int no = -1; char b[4]; if (no < 0) no = GetEnvironmentVariableA("REX64_NOLACK", b, 4) != 0; return no ? 0 : rexh_lacks(dll, fn, 0); }
