/*
 * shimapi75.c - RetroExtender shim, batch 75: InterlockedIncrement and
 *               InterlockedDecrement that return the new value
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 4.0 and Windows 98 return the new value of the variable.  The
 * systems before them (Windows NT 3.1 ... 3.51, Windows 95) only promise
 * the sign of it: zero when the result is zero, something negative or
 * positive otherwise.  Today's programs count references with the returned
 * number ("if (InterlockedIncrement(&n) == 1)", Release() returning it).
 *
 * The functions here return the new value on every system; the patcher
 * binds a program to them only where the system's own do not (rexh_ilk()
 * in rexhost.h measures it, rexsh_ilk_override() below does the same for
 * GetProcAddress at run time).
 */
#define REXAPI
#include <windows.h>
#include "rex.h"
#include "../common/rexlegacy.h"

REXAPI LONG WINAPI rex_InterlockedIncrement(LONG volatile *p)
{
    return rexl_add((long volatile *)p, 1);
}

REXAPI LONG WINAPI rex_InterlockedDecrement(LONG volatile *p)
{
    return rexl_add((long volatile *)p, -1);
}

int rexsh_ilk_override(const char *name)
{
    static int old = -1;
    if (rexl_ncmp(name, "InterlockedIncrement") && rexl_ncmp(name, "InterlockedDecrement")) return 0;
    if (old < 0) { LONG v = 5, r = InterlockedIncrement(&v), d; v = 9; d = InterlockedDecrement(&v); old = r != 6 || d != 8; }
    return old;
}
