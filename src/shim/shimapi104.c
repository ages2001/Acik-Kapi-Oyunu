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
/* A bitmap that no DC takes: one that is still selected into a DC of the program's, or one of another depth than the
 * display's (CreateBitmap with 32 bits on a display of 16).  The list got whatever a new DC holds, black pictures; it gets a
 * copy of the pixels here.  Measured on NT 3.1 with src/test/ilstr.c for the first case.  (HWMonitor's strip of 32 bits is
 * empty before it comes here: its own SelectObject was refused, so its tree has black squares on a display of 16 bits.) */
static HBITMAP free104(HBITMAP b, HBITMAP *made)
{
    HDC d; HGDIOBJ o; BITMAP bm; LONG n; void *p; HBITMAP c = NULL;
    *made = NULL;
    if (!b || !GetObjectA(b, sizeof bm, &bm) || (d = CreateCompatibleDC(NULL)) == NULL) return b;
    o = SelectObject(d, b); if (o) SelectObject(d, o);
    DeleteDC(d);
    if (o) return b;
    n = (LONG)((((DWORD)bm.bmWidth * bm.bmBitsPixel + 15) >> 4) << 1) * bm.bmHeight * bm.bmPlanes;
    p = n > 0 ? HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (DWORD)n) : NULL;
    if (p && GetBitmapBits(b, n, p) > 0) c = CreateBitmap(bm.bmWidth, bm.bmHeight, bm.bmPlanes, bm.bmBitsPixel, p);
    if (p) HeapFree(GetProcessHeap(), 0, p);
    return c ? (*made = c) : b;
}
REXAPI int WINAPI rex_ImageList_AddMasked(HANDLE il, HBITMAP b, COLORREF c)
{
    typedef int (WINAPI *P)(HANDLE, HBITMAP, COLORREF); P f = (P)cc104("ImageList_AddMasked"); HBITMAP m; int r;
    if (!f) return -1;                                        /* (no COMCTL32 with image lists) */
    r = f(il, free104(b, &m), c); if (m) DeleteObject(m);
    return r;
}
REXAPI int WINAPI rex_ImageList_Add(HANDLE il, HBITMAP b, HBITMAP k)
{
    typedef int (WINAPI *P)(HANDLE, HBITMAP, HBITMAP); P f = (P)cc104("ImageList_Add"); HBITMAP m, n; int r;
    if (!f) return -1;
    b = free104(b, &m); k = free104(k, &n); r = f(il, b, k); if (m) DeleteObject(m); if (n) DeleteObject(n);
    return r;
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
