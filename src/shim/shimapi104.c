/*
 * RetroExtender - REXSHIM: Windows' behaviour for functions of the ReactOS
 * COMCTL32 that RetroExtender gives old hosts (RXCOMCTL.DLL).
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * ImageList_ReplaceIcon at an index at or past the image count: ReactOS's
 * returned the index but added no image (measured on NT 3.1: count 0 after
 * ReplaceIcon at 0, 1, 2 of a new list - Process Explorer, which fills its
 * icon cache by slot number, drew no process icons).  Windows' list holds
 * the image at that index, so the list is grown to it first.  A handle that
 * is not an icon is refused as Windows does.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

typedef int (WINAPI *IL_RI104)(HANDLE, int, HICON);
typedef int (WINAPI *IL_CNT104)(HANDLE);
typedef BOOL (WINAPI *IL_SET104)(HANDLE, UINT);

static FARPROC cc104(const char *fn)
{
    HMODULE m = GetModuleHandleA("RXCOMCTL.DLL");
    if (!m) m = GetModuleHandleA("COMCTL32.DLL");
    return m ? GetProcAddress(m, fn) : NULL;
}
REXAPI int WINAPI rex_ImageList_ReplaceIcon(HANDLE il, int i, HICON ic)
{
    IL_RI104 ri = (IL_RI104)cc104("ImageList_ReplaceIcon");
    IL_CNT104 cnt = (IL_CNT104)cc104("ImageList_GetImageCount");
    IL_SET104 set = (IL_SET104)cc104("ImageList_SetImageCount");
    int n, r;
    ICONINFO ii;
    if (!ri) return -1;
    /* not an icon (Process Explorer passes ExtractIcon's 1, "not a program
     * file"): Windows' list takes nothing and fails; ReactOS's kept an empty
     * frame, drawn for every process without an icon */
    if (!ic || !GetIconInfo(ic, &ii)) return -1;
    if (ii.hbmMask) DeleteObject(ii.hbmMask);
    if (ii.hbmColor) DeleteObject(ii.hbmColor);
    if (i < 0 || !cnt || !set || !il) return ri(il, i, ic);
    n = cnt(il);
    if (i < n) return ri(il, i, ic);
    if (i == n) return ri(il, -1, ic);                 /* the next one: appended */
    if (!set(il, (UINT)i + 1)) return -1;              /* further: the list grows to it */
    r = ri(il, i, ic);
    if (r < 0) set(il, (UINT)n);
    return r;
}
