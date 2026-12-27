/*
 * shimapi362.c - REXSHIM batch 362: RedrawWindow with a region on Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * On NT 3.1 a region is known to the program and to the GDI server under two
 * numbers.  InvalidateRgn, ValidateRgn, GetUpdateRgn, ScrollDC and
 * ScrollWindowEx turn the program's into the server's (GdiConvertRegion);
 * RedrawWindow was forgotten: it hands over the program's number, and the
 * server takes whatever region has that number there - and moves it, 30 pixels
 * on with each call in the probe (src/test/rdwtest.c; read in USER32).
 *
 * Word 2007 marks the line somebody types in that way, asks GetUpdateRgn what
 * to draw and was told "nothing": what was typed did not appear.
 *
 * The region given on is a copy, because the server moves it to the screen's
 * coordinates and leaves it there.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#define REXAPI

REXAPI BOOL WINAPI rex_RedrawWindow(HWND h, const RECT *r, HRGN g, UINT f)
{
    typedef HANDLE (WINAPI *P)(HRGN); static P conv; static int nt31 = -1; HRGN c; HANDLE s; BOOL ok;
    if (nt31 < 0) { DWORD v = GetVersion(); nt31 = !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3 && HIBYTE(LOWORD(v)) < 50; if (nt31) conv = (P)rexl_proc("GDI32.DLL", "GdiConvertRegion"); }
    if (!g || !conv || !(f & (RDW_INVALIDATE | RDW_VALIDATE))) return RedrawWindow(h, r, conv ? NULL : g, f);
    if ((c = CreateRectRgn(0, 0, 0, 0)) == NULL) return FALSE;
    if (CombineRgn(c, g, NULL, RGN_COPY) == ERROR || (s = conv(c)) == NULL) { DeleteObject(c); SetLastError(ERROR_INVALID_HANDLE); return FALSE; }
    ok = RedrawWindow(h, NULL, (HRGN)s, f);
    DeleteObject(c);
    return ok;
}
