/*
 * rexexst.h - extended window styles the running system refuses
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 4.0 makes no window at all when its extended style has a bit it
 * does not know, and sets no error (measured on SP1, USER32 CreateWindowExW:
 * "test exstyle, 0FFF88800h", for programs marked 4.0 and later).  HxD 2.5
 * asks for WS_EX_COMPOSITED (Windows XP) and ended at its start.  The same test
 * stands behind the controls of a dialog template: the whole dialog fails.
 * Such bits ask for something the system has not; they are left out.
 */
#ifndef REXEXST_H
#define REXEXST_H
#include <windows.h>
static DWORD rexl_exstyle(DWORD ex)
{
    DWORD v = GetVersion();
    if (v & 0x80000000UL) return ex;
    if (LOBYTE(LOWORD(v)) == 4) return ex & 0x000777FFUL;
    return ex;
}
#endif
