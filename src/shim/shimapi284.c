/*
 * shimapi284.c - REXSHIM batch 284: the size of dialog windows on Windows NT 3.x
 * by ages2001
 *
 * A window with a title bar and DS_MODALFRAME has a frame of five pixels on
 * Windows NT 3.x (the dialog frame of Windows 3.x), one with a title bar only a
 * line.  Since Windows 95 / NT 4.0 both have the same frame, and programs ask
 * AdjustWindowRect(rect, the dialog's style, FALSE) - without the extended style
 * WS_EX_DLGMODALFRAME, which the dialog manager derives from DS_MODALFRAME.
 * NT 3.1 answers for the line, and the dialog gets eight pixels too narrow and
 * too low.  Measured: COMCTL32's property sheets came up without their margin
 * on the right (Media Player Classic's options: the page touched the window's
 * frame, and the end of its title was cut off and drawn in white).
 * (src/common/rexfix.h names both functions for these systems.)
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#define REXAPI

static int nt3x284(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
static FARPROC user284(const char *n) { return GetProcAddress(GetModuleHandleA("USER32.DLL"), n); }

REXAPI BOOL WINAPI rex284_AdjustWindowRectEx(LPRECT r, DWORD style, BOOL menu, DWORD ex)
{
    typedef BOOL (WINAPI *P)(LPRECT, DWORD, BOOL, DWORD); static P p;
    if (!p) p = (P)user284("AdjustWindowRectEx");
    if ((style & DS_MODALFRAME) && (style & WS_CAPTION) && !(style & WS_THICKFRAME) && nt3x284()) ex |= WS_EX_DLGMODALFRAME;
    return p ? p(r, style, menu, ex) : FALSE;
}
REXAPI BOOL WINAPI rex284_AdjustWindowRect(LPRECT r, DWORD style, BOOL menu) { return rex284_AdjustWindowRectEx(r, style, menu, 0); }
