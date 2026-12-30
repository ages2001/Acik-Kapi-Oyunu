/*
 * RetroExtender - probe: the DC an owner-drawn list view hands out
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * Text mode and colours in WM_DRAWITEM, item not selected / selected without
 * and with the focus; the same in custom draw.  Free Download Manager sets
 * the text colour alone and lets the control's DC do the rest.
 */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>
static const char *g_step = "";
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM l)
{
    if (m == WM_DRAWITEM) {
        DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)l;
        printf("%-26s item %u action %X state %X  mode %d  back %06lX  text %06lX  align %X\n", g_step, d->itemID, d->itemAction, d->itemState, GetBkMode(d->hDC), GetBkColor(d->hDC), GetTextColor(d->hDC), GetTextAlign(d->hDC));
        return TRUE;
    }
    if (m == WM_NOTIFY && ((NMHDR *)l)->code == (UINT)NM_CUSTOMDRAW) {
        NMLVCUSTOMDRAW *n = (NMLVCUSTOMDRAW *)l;
        printf("%-26s custom draw stage %lX item %ld  mode %d\n", g_step, n->nmcd.dwDrawStage, (long)n->nmcd.dwItemSpec, GetBkMode(n->nmcd.hdc));
        return n->nmcd.dwDrawStage == CDDS_PREPAINT ? CDRF_NOTIFYITEMDRAW : CDRF_DODEFAULT;
    }
    return DefWindowProcA(w, m, a, l);
}
static void step(HWND v, const char *s) { g_step = s; RedrawWindow(v, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ERASE); fflush(stdout); }
int main(void)
{
    WNDCLASSA c; HWND w, v; LVITEMA it; LVCOLUMNA k; int i;
    InitCommonControls(); memset(&c, 0, sizeof c); c.lpfnWndProc = proc; c.hInstance = GetModuleHandleA(NULL); c.lpszClassName = "LVOD"; RegisterClassA(&c);
    printf("face %06lX  window %06lX  highlight %06lX\n", GetSysColor(COLOR_BTNFACE), GetSysColor(COLOR_WINDOW), GetSysColor(COLOR_HIGHLIGHT));
    w = CreateWindowA("LVOD", "lvod", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 400, 200, NULL, NULL, c.hInstance, NULL);
    for (i = 0; i < 2; i++) {
        v = CreateWindowA("SysListView32", "", WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SHOWSELALWAYS | (i ? 0 : LVS_OWNERDRAWFIXED), 0, 0, 380, 150, w, (HMENU)5, c.hInstance, NULL);
        memset(&k, 0, sizeof k); k.mask = LVCF_WIDTH | LVCF_TEXT; k.cx = 100; k.pszText = "Name"; ListView_InsertColumn(v, 0, &k);
        memset(&it, 0, sizeof it); it.mask = LVIF_TEXT; it.pszText = "One"; ListView_InsertItem(v, &it); it.iItem = 1; it.pszText = "Two"; ListView_InsertItem(v, &it);
        SetFocus(w); step(v, "nothing selected"); ListView_SetItemState(v, 1, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED); step(v, "selected, no focus"); SetForegroundWindow(w); SetFocus(v); step(v, "selected, focus");
        if (!i) {
            HDC dc = GetDC(w), md = CreateCompatibleDC(dc); HBITMAP b = CreateCompatibleBitmap(dc, 400, 200); HGDIOBJ o = SelectObject(md, b);
            g_step = "WM_PAINT with a DC"; printf("the DC before: mode %d\n", GetBkMode(md)); SendMessageA(v, WM_PAINT, (WPARAM)md, 0); printf("the DC after: mode %d\n", GetBkMode(md));
            g_step = "WM_PRINTCLIENT"; SendMessageA(v, WM_PRINTCLIENT, (WPARAM)md, PRF_CLIENT); SelectObject(md, o); DeleteObject(b); DeleteDC(md); ReleaseDC(w, dc);
            SendMessageA(v, 0x1036 /* LVM_SETEXTENDEDLISTVIEWSTYLE */, 0, 0x20 | 0x10 | 0x4000); step(v, "full row, header drag, tips");
            SendMessageA(v, 0x1036, 0, 0x20 | 0x10000); step(v, "full row, double buffer"); SetFocus(w); step(v, "the same, no focus");
            g_step = "focus comes"; SetFocus(v); printf("focus %s\n", GetFocus() == v ? "there" : "NOT there"); UpdateWindow(v); g_step = "focus goes"; SetFocus(w); UpdateWindow(v); g_step = "end";
        }
        DestroyWindow(v);
    }
    DestroyWindow(w); return 0;
}
