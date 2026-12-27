/*
 * ieframe_late.c - RetroExtender: what Wine's IEFRAME.DLL wants of other DLLs
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * SHSetParentHwnd is SHLWAPI.DLL's function 167, without a name: mingw-w64's
 * library of that DLL does not have it, and the SHLWAPI.DLL of Internet
 * Explorer 4 and 5 has other functions under some of those numbers.  It is
 * small enough to be here (Wine 11.0, dlls/shlwapi/ordinal.c, LGPL 2.1).
 */
#include <windows.h>

static void bits(HWND w, LONG mask, LONG set)
{
    LONG old = GetWindowLongW(w, GWL_STYLE), now = (old & ~mask) | set;
    if (now != old) SetWindowLongW(w, GWL_STYLE, now);
}
HWND WINAPI SHSetParentHwnd(HWND w, HWND parent)
{
    if (GetParent(w) == parent) return NULL;
    bits(w, WS_CHILD | WS_POPUP, parent ? WS_CHILD : WS_POPUP);
    return parent ? SetParent(w, parent) : NULL;
}
