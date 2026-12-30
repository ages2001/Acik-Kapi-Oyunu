/*
 * shimapi473.c - RetroExtender shim, batch 473: the DC a list view hands to
 *                the program that draws its items
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * Measured with the probe LVOD on Windows 98 (COMCTL32 4.72) and XP (5.82 and
 * 6.0), which all do the same: in WM_DRAWITEM of an owner-drawn list and in
 * its custom draw text is written without a ground (TRANSPARENT), in the
 * list's own colours; the state says "selected" and "focus" as the item has
 * them, whether or not the list has the focus; and when the focus comes or
 * goes the whole item is drawn again (ODA_DRAWENTIRE).
 *
 * The common controls of the runtime (RXCOMCTL.DLL, from ReactOS) left the
 * DC opaque, put the colours of a selection into it, and sent a call of its
 * own for the focus with a fresh DC and without the selection.  Free Download
 * Manager 3.9 sets the text colour alone: its selected line had white and
 * grey boxes behind the words.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define LVM473 0x1000
int rexsh_ros_here(void);                               /* shimapi17.c: RXCOMCTL.DLL is ReactOS's */
static int ours473(HWND v)
{
    char c[20]; c[0] = 0;
    return v && GetModuleHandleA("RXCOMCTL.DLL") && rexsh_ros_here() && GetClassNameA(v, c, sizeof c) && !lstrcmpiA(c, "SysListView32");
}
/* before the message goes out: 1 = it does not, *r is the answer; *back: a DC whose text mode is put back after it */
int rexsh_lvdraw(UINT m, LPARAM l, LRESULT *r, HDC *back)
{
    if (!l || IsBadReadPtr((void *)l, sizeof(NMHDR))) return 0;
    if (m == WM_NOTIFY) {
        const NMHDR *n = (const NMHDR *)l; HDC dc;
        if ((int)n->code != -12 /* NM_CUSTOMDRAW */ || !ours473(n->hwndFrom)) return 0;
        dc = ((const HDC *)(n + 1))[1];                 /* NMCUSTOMDRAW: hdr, dwDrawStage, hdc */
        if (dc && GetBkMode(dc) == OPAQUE) { SetBkMode(dc, TRANSPARENT); *back = dc; }
        return 0;
    }
    {
        DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)l; UINT st; COLORREF t, b;
        if (IsBadReadPtr(d, sizeof *d) || d->CtlType != 102 /* ODT_LISTVIEW */ || !ours473(d->hwndItem)) return 0;
        if (d->itemAction == ODA_FOCUS) { InvalidateRect(d->hwndItem, &d->rcItem, TRUE); *r = TRUE; return 1; }
        st = (UINT)SendMessageA(d->hwndItem, LVM473 + 44 /* LVM_GETITEMSTATE */, d->itemID, 3);
        d->itemState = (d->itemState & ~(UINT)(ODS_SELECTED | ODS_FOCUS)) | ((st & 2) ? ODS_SELECTED : 0) | ((st & 1) ? ODS_FOCUS : 0);
        SetBkMode(d->hDC, TRANSPARENT);
        if (st & 2) {                                   /* (the others have the list's, or what custom draw said) */
            t = (COLORREF)SendMessageA(d->hwndItem, LVM473 + 35 /* LVM_GETTEXTCOLOR */, 0, 0); b = (COLORREF)SendMessageA(d->hwndItem, LVM473 + 37 /* LVM_GETTEXTBKCOLOR */, 0, 0);
            SetTextColor(d->hDC, (t & 0xFF000000UL) ? GetSysColor(COLOR_WINDOWTEXT) : t); SetBkColor(d->hDC, (b & 0xFF000000UL) ? GetSysColor(COLOR_WINDOW) : b);
        }
    }
    return 0;
}
void rexsh_lvdrawn(HDC back) { if (back && GetBkMode(back) == TRANSPARENT) SetBkMode(back, OPAQUE); }
