/*
 * rnwin.c - REXNET.DLL: common controls, taken when they are needed
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Only CRYPTUI's dialogs use COMCTL32.  Windows NT 3.x has one without image
 * lists and property sheets; a program started through RetroExtender has the
 * ReactOS one beside it, and LoadLibrary("comctl32.dll") gives the one the
 * program uses.  So REXNET does not import COMCTL32, it asks at run time.
 */
#include <stdarg.h>
#include <windef.h>
#include <winbase.h>
#include <wingdi.h>
#include <winuser.h>
#include <commctrl.h>
#include "wine/debug.h"
WINE_DEFAULT_DEBUG_CHANNEL(cryptui);

static FARPROC cc(const char *n)
{
    static HMODULE m; FARPROC f;
    if (!m) m = LoadLibraryA("comctl32.dll");
    f = m ? GetProcAddress(m, n) : NULL;
    if (!f) WARN("comctl32 has no %s\n", n);
    return f;
}
#define F(ret, name, par, arg, bad) ret WINAPI name par { ret (WINAPI *f) par = (void *)cc(#name); return f ? f arg : (bad); }
F(INT_PTR, PropertySheetW, (LPCPROPSHEETHEADERW h), (h), -1)
F(HIMAGELIST, ImageList_Create, (int x, int y, UINT fl, int n, int g), (x, y, fl, n, g), NULL)
F(BOOL, ImageList_Destroy, (HIMAGELIST l), (l), FALSE)
F(int, ImageList_AddMasked, (HIMAGELIST l, HBITMAP b, COLORREF m), (l, b, m), -1)
F(COLORREF, ImageList_SetBkColor, (HIMAGELIST l, COLORREF c), (l, c), CLR_NONE)
