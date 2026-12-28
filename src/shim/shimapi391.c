/*
 * shimapi391.c - RetroExtender shim, batch 391: GetRandomRgn as Windows NT answers it
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The system region of a window's DC (SYSRGN, 4: during WM_PAINT the part that has
 * to be drawn) counts from the corner of the screen on Windows NT and from the corner
 * of the DC on 95, 98 and ME (measured: src/test/rgntst.c).  Gecko and others move
 * it by the place of the window without asking what system they run on, so on 9x a
 * window painted another part than the one uncovered, and what had lain over it
 * stayed there (Java's set-up on 98, a window of the browser control).
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#define REXAPI

REXAPI int WINAPI rex_GetRandomRgn(HDC dc, HRGN rgn, INT which)
{
    typedef int (WINAPI *PGR)(HDC, HRGN, INT); static PGR sys;
    POINT o; int r;
    if (!sys) sys = (PGR)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "GetRandomRgn");
    if (!sys) { SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return -1; }
    r = sys(dc, rgn, which);
    if (r == 1 && which == 4 && (GetVersion() & 0x80000000UL) && GetDCOrgEx(dc, &o)) OffsetRgn(rgn, o.x, o.y);
    return r;
}
