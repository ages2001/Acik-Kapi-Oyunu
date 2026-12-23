/*
 * shimapi329.c - RetroExtender shim, batch 329: controls by their numbers on Windows 95, 98 and ME
 * by ages2001
 *
 * A control's number has 16 bits there.  A dialog template's -1 (IDC_STATIC)
 * is kept as 65535, and GetDlgItem(dialog, -1) finds nothing (measured on 98
 * with src/test/dlgid.c, extended and classic templates alike); on Windows NT
 * it finds the first such label.  Programs of today move and stretch their
 * unnumbered labels so: the white background of Rufus's messages stayed at
 * its first height, and the text went over its edge.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif

REXAPI HWND WINAPI rex_GetDlgItem(HWND dlg, int id)
{
    HWND w = (GetDlgItem)(dlg, id); DWORD e;
    if (w || !(GetVersion() & 0x80000000UL) || id == (int)LOWORD((DWORD)id)) return w;
    e = GetLastError(); w = (GetDlgItem)(dlg, (int)LOWORD((DWORD)id));
    if (w) SetLastError(e);
    return w;
}
