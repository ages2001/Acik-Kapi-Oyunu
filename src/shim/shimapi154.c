/*
 * RetroExtender - REXSHIM batch 154: owner-drawn menus on Windows NT 3.x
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
 * Programs made with Delphi / C++Builder draw the items of a menu that has
 * pictures themselves, those of the menu bar with them.  Measured on NT 3.1
 * (UltraISO 9.76):
 *
 *   the bar  had no height, so there was no menu bar.  InsertMenuItem gives
 *       an item with a submenu an identifier of its own (Windows 95 / NT
 *       4.0); NT 3.x keeps the submenu's handle in that place and names it in
 *       WM_MEASUREITEM - the program knows no such item and leaves the size
 *       0.  NT 3.x also draws a submenu arrow into every owner-drawn item of
 *       a bar.  Such an item's text is known (InsertMenuItem got it), and in
 *       a bar the item is written as text here, as NT 3.x writes all others.
 *   its menus  : the identifier the program gave is put into WM_MEASUREITEM
 *       and WM_DRAWITEM while a menu is open.
 *   the text  : what a program writes straight into the DC of WM_DRAWITEM
 *       does not appear (shimapi150.c), a bitmap copied there does: the
 *       program draws into a bitmap of the item's size.
 *
 * What InsertMenuItem / SetMenuItemInfo were told about an item and NT 3.x
 * does not keep - identifier of a submenu's item, item data - is kept here
 * and given back by GetMenuItemInfo (shimapi12.c).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
HBITMAP rexsh_compat_bitmap(HDC dc, int w, int h);                /* shimapi17.c */

#define REXAPI
typedef struct { int pos, ord; HMENU sub; UINT id; } RX_MISIG;           /* (shimapi88.c has it too) */
void rexsh_dc_changed(void);                             /* shimapi17.c */

/* An item is known by its submenu, else by the identifier NT keeps - and, as several items may have the same one (separators, the
 * Start menu of Windows NT 4.0's Explorer: all of them 1FFh) and each its own data, by how many of that identifier stand before it. */
typedef struct { HMENU m, sub; UINT nid; int ord; UINT id; BYTE hasid, own, hasdata; ULONG_PTR data; WCHAR *text; } MI154;
static MI154 *g_mi; static int g_min, g_mic;
static CRITICAL_SECTION g_cs154; static LONG g_csi154;
static void lock154(void) { rexl_cs_once(&g_csi154, &g_cs154); EnterCriticalSection(&g_cs154); }
#define unlock154() LeaveCriticalSection(&g_cs154)

static int nt3_154(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3; }
static MI154 *find154(HMENU m, HMENU sub, UINT id, int ord)               /* ord < 0: the first of them */
{
    int i; MI154 *r = NULL;
    for (i = 0; i < g_min; i++) if ((!m || g_mi[i].m == m) && g_mi[i].sub == sub && (sub || (g_mi[i].nid == id && (ord < 0 || g_mi[i].ord == ord)))) { if (sub || ord >= 0) return &g_mi[i]; if (!r || g_mi[i].ord < r->ord) r = &g_mi[i]; }
    return r;
}
/* which item stands at pos */
static void sig154(HMENU m, int pos, HMENU *sub, UINT *id, int *ord)
{
    int i;
    *sub = GetSubMenu(m, pos); *id = *sub ? 0 : GetMenuItemID(m, pos); *ord = 0;
    if (!*sub) for (i = 0; i < pos; i++) if (GetMenuItemID(m, i) == *id && !GetSubMenu(m, i)) ++*ord;
}
static void drop154(int i)
{
    if (g_mi[i].text) HeapFree(GetProcessHeap(), 0, g_mi[i].text);
    g_mi[i] = g_mi[--g_min];
}
/* the menu is filled anew (its handle may have been another menu's): nothing of it is known; sub: nothing of that one */
void rexsh_mi_clear(HMENU m, HMENU sub)
{
    int i, all;
    if (!g_min) return;
    all = GetMenuItemCount(m) <= 0;
    if (!all && !sub) return;
    lock154();
    for (i = g_min - 1; i >= 0; i--) if (g_mi[i].m == m && (all || g_mi[i].sub == sub)) drop154(i);
    unlock154();
}
/* an item came in at pos (it is there now) */
void rexsh_mi_ins(HMENU m, int pos)
{
    HMENU sub; UINT id; int ord, i;
    if (!g_min || pos < 0) return;
    sig154(m, pos, &sub, &id, &ord); if (sub) return;
    lock154();
    for (i = 0; i < g_min; i++) if (g_mi[i].m == m && !g_mi[i].sub && g_mi[i].nid == id && g_mi[i].ord >= ord) g_mi[i].ord++;
    unlock154();
}
void rexsh_mi_sig(HMENU m, int pos, RX_MISIG *q) { q->pos = pos; q->sub = NULL; q->id = 0; q->ord = 0; if (g_min && pos >= 0) sig154(m, pos, &q->sub, &q->id, &q->ord); else q->pos = -1; }
/* the item q was of is gone */
void rexsh_mi_del(HMENU m, const RX_MISIG *q)
{
    int i;
    if (!g_min || q->pos < 0) return;
    lock154();
    for (i = g_min - 1; i >= 0; i--) {
        if (g_mi[i].m != m || g_mi[i].sub != q->sub || (!q->sub && g_mi[i].nid != q->id)) continue;
        if (q->sub || g_mi[i].ord == q->ord) drop154(i); else if (g_mi[i].ord > q->ord) g_mi[i].ord--;
    }
    unlock154();
}
/* the item at q->pos was q and may have another identifier or submenu now: what is known of it stays with it */
void rexsh_mi_moved(HMENU m, const RX_MISIG *q)
{
    HMENU sub; UINT id; int ord, i; MI154 *e;
    if (!g_min || q->pos < 0) return;
    sig154(m, q->pos, &sub, &id, &ord);
    if (sub == q->sub && (sub || id == q->id)) return;
    lock154();
    e = find154(m, q->sub, q->id, q->ord);
    if (e) { e->m = NULL; }
    for (i = 0; i < g_min; i++) if (g_mi[i].m == m && !g_mi[i].sub) {
        if (!q->sub && g_mi[i].nid == q->id && g_mi[i].ord > q->ord) g_mi[i].ord--;
        if (!sub && g_mi[i].nid == id && g_mi[i].ord >= ord) g_mi[i].ord++;
    }
    if (e) { e->m = m; e->sub = sub; e->nid = id; e->ord = ord; }
    unlock154();
}
/* what is known of an item; id / data / text NULL: as before */
void rexsh_mi_note(HMENU m, int pos, const UINT *id, int own, const ULONG_PTR *data, const WCHAR *text)
{
    MI154 *e; int i, ord; HMENU sub; UINT cur;
    if (!nt3_154() || !m || pos < 0) return;
    sig154(m, pos, &sub, &cur, &ord);
    lock154();
    e = find154(m, sub, cur, ord);
    if (!e && g_min == g_mic) {
        for (i = g_min - 1; i >= 0; i--) if (!IsMenu(g_mi[i].m)) drop154(i);
        if (g_min == g_mic) {
            MI154 *q = (MI154 *)(g_mi ? HeapReAlloc(GetProcessHeap(), 0, g_mi, (SIZE_T)(g_mic + 128) * sizeof *q) : HeapAlloc(GetProcessHeap(), 0, 128 * sizeof *q));
            if (!q) { unlock154(); return; }
            g_mi = q; g_mic += 128;
        }
    }
    if (!e) { e = &g_mi[g_min++]; memset(e, 0, sizeof *e); e->m = m; e->sub = sub; e->nid = e->id = cur; e->ord = ord; }
    if (id) { e->id = *id; e->hasid = 1; }
    if (own >= 0) e->own = (BYTE)own;
    if (data) { e->data = *data; e->hasdata = 1; }
    if (text) {
        if (e->text) HeapFree(GetProcessHeap(), 0, e->text);
        e->text = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(lstrlenW(text) + 1) * sizeof(WCHAR));
        if (e->text) lstrcpyW(e->text, text);
    }
    unlock154();
}
/* 1 = something is known of the item; each pointer may be NULL */
int rexsh_mi_get(HMENU m, int pos, UINT *rid, ULONG_PTR *data, int *own, WCHAR *text, int cap)
{
    MI154 *e; HMENU sub; UINT id; int ord;
    if (text && cap) text[0] = 0;
    if (!g_min || pos < 0) return 0;
    sig154(m, pos, &sub, &id, &ord);
    lock154();
    e = find154(m, sub, id, ord);
    if (e) {
        if (rid && e->hasid) *rid = e->id;
        if (data && e->hasdata) *data = e->data;
        if (own) *own = e->own;
        if (text && cap && e->text) { int i; for (i = 0; i < cap - 1 && e->text[i]; i++) text[i] = e->text[i]; text[i] = 0; }
    }
    unlock154();
    return e != NULL;
}
/* the identifier given to the item that opens this submenu */
int rexsh_mi_subid(HMENU sub, UINT *id)
{
    MI154 *e; int ok;
    if (!g_min || !sub) return 0;
    lock154();
    e = find154(NULL, sub, 0, 0); ok = e && e->hasid;
    if (ok) *id = e->id;
    unlock154();
    return ok;
}

/* ---- a menu becomes a window's bar ---- */
BOOL rexsh_ins88(HMENU h, UINT p, UINT f, UINT_PTR id, LPCWSTR s);        /* shimapi88.c: symbols, right-justified; the table is left as it is */
#define insert154 rexsh_ins88
static void bar154(HMENU m)
{
    int i, n = GetMenuItemCount(m); WCHAR t[256];
    for (i = 0; i < n; i++) {
        HMENU sub = GetSubMenu(m, i); UINT st = GetMenuState(m, (UINT)i, MF_BYPOSITION), id = sub ? 0 : GetMenuItemID(m, i); int own = 0;
        if (st == 0xFFFFFFFFUL) continue;
        if (sub) st &= 0xFF; else if (!(st & MF_OWNERDRAW)) continue;       /* (a submenu's item: the high byte counts its items) */
        if (!rexsh_mi_get(m, i, NULL, NULL, &own, t, 256) || !own || !t[0]) continue;
        RemoveMenu(m, (UINT)i, MF_BYPOSITION);                              /* (ModifyMenu would destroy the submenu) */
        insert154(m, (UINT)i, MF_BYPOSITION | MF_STRING | (st & (MF_GRAYED | MF_DISABLED | MF_CHECKED | MF_MENUBREAK | MF_MENUBARBREAK)) | (sub ? MF_POPUP : 0),
                          sub ? (UINT_PTR)sub : id, t);
        rexsh_mi_note(m, i, NULL, 0, NULL, NULL);
    }
}
REXAPI BOOL WINAPI rex_SetMenu(HWND w, HMENU m)
{
    if (m && nt3_154() && g_min) bar154(m);
    return SetMenu(w, m);
}

/* ---- the owner window while a menu is open ---- */
static LRESULT call154(WNDPROC old, int uni, HWND h, UINT m, WPARAM w, LPARAM l) { return uni ? CallWindowProcW(old, h, m, w, l) : CallWindowProcA(old, h, m, w, l); }
int rexsh_od_item(WNDPROC old, int uni, HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r)
{
    UINT id;
    if (m == WM_MEASUREITEM && l) {
        MEASUREITEMSTRUCT *q = (MEASUREITEMSTRUCT *)l;
        if (q->CtlType != ODT_MENU) return 0;
        if (rexsh_mi_subid((HMENU)(UINT_PTR)q->itemID, &id)) q->itemID = id;
        *r = call154(old, uni, h, m, w, l);
        return 1;
    }
    if (m == WM_DRAWITEM && l) {
        const DRAWITEMSTRUCT *d = (const DRAWITEMSTRUCT *)l; DRAWITEMSTRUCT c; HDC dc; HBITMAP bm; HGDIOBJ ob, of; int x, y, cx, cy;
        if (d->CtlType != ODT_MENU) return 0;
        c = *d; x = d->rcItem.left; y = d->rcItem.top; cx = d->rcItem.right - x; cy = d->rcItem.bottom - y;
        if (rexsh_mi_subid((HMENU)(UINT_PTR)d->itemID, &id)) c.itemID = id;
        if (cx <= 0 || cy <= 0) { *r = call154(old, uni, h, m, w, (LPARAM)&c); return 1; }
        /* the whole menu, not the item alone: a program may draw beside its item (the strip along the Start menu of Windows NT 4.0) */
        { RECT b; if (GetClipBox(d->hDC, &b) > NULLREGION && b.left <= x && b.top <= y && b.right >= x + cx && b.bottom >= y + cy && b.right - b.left < 2000 && b.bottom - b.top < 2000) { x = b.left; y = b.top; cx = b.right - x; cy = b.bottom - y; } }
        dc = CreateCompatibleDC(d->hDC); bm = dc ? rexsh_compat_bitmap(d->hDC, cx, cy) : NULL;
        if (!bm) { if (dc) DeleteDC(dc); *r = call154(old, uni, h, m, w, (LPARAM)&c); return 1; }
        ob = SelectObject(dc, bm); of = SelectObject(dc, GetCurrentObject(d->hDC, OBJ_FONT));
        BitBlt(dc, 0, 0, cx, cy, d->hDC, x, y, SRCCOPY);
        SetTextColor(dc, GetTextColor(d->hDC)); SetBkColor(dc, GetBkColor(d->hDC)); SetBkMode(dc, GetBkMode(d->hDC));
        SetViewportOrgEx(dc, -x, -y, NULL);
        rexsh_dc_changed();
        c.hDC = dc;
        *r = call154(old, uni, h, m, w, (LPARAM)&c);
        SetMapMode(dc, MM_TEXT); SetViewportOrgEx(dc, 0, 0, NULL); SetWindowOrgEx(dc, 0, 0, NULL); SelectClipRgn(dc, NULL);
        BitBlt(d->hDC, x, y, cx, cy, dc, 0, 0, SRCCOPY); GdiFlush();
        SelectObject(dc, ob); SelectObject(dc, of); DeleteObject(bm); DeleteDC(dc);
        rexsh_dc_changed();
        return 1;
    }
    return 0;
}
#define MAX154 8
static struct { HWND h; WNDPROC old; int uni; void *fit; } g_sub154[MAX154];
int rexsh_menu_ours(HWND h, UINT m, LPARAM l);                    /* shimapi150.c: menus higher than the screen, text in any script */
void rexsh_menu_fit(void **set, HMENU m);
void rexsh_menu_unfit(void **set, HMENU m);
static int slot154(HWND h) { int i; for (i = MAX154 - 1; i >= 0; i--) if (g_sub154[i].h == h) return i; return -1; }
static LRESULT CALLBACK proc154(HWND h, UINT m, WPARAM w, LPARAM l)
{
    LRESULT r; int i = slot154(h);
    if (i < 0) return DefWindowProcA(h, m, w, l);
    if (rexsh_menu_ours(h, m, l)) return TRUE;
    if (rexsh_od_item(g_sub154[i].old, g_sub154[i].uni, h, m, w, l, &r)) return r;
    if (m == WM_INITMENUPOPUP && w && !HIWORD(l)) {
        rexsh_menu_unfit(&g_sub154[i].fit, (HMENU)w);
        r = call154(g_sub154[i].old, g_sub154[i].uni, h, m, w, l);
        rexsh_menu_fit(&g_sub154[i].fit, (HMENU)w);
        return r;
    }
    return call154(g_sub154[i].old, g_sub154[i].uni, h, m, w, l);
}
/* DefWindowProc (shimapi80.c) got the command that opens the menu bar: it
 * returns when the menus are closed again */
int rexsh_menuloop(HWND h, UINT m, WPARAM w, LPARAM l, int wide, LRESULT *r)
{
    int i, uni; HWND o = h; DWORD pid = 0;
    /* the keys come to the window with the focus, often a control: the menu is its main window's */
    while (o && (GetWindowLongA(o, GWL_STYLE) & (WS_CHILD | WS_POPUP)) == WS_CHILD) o = GetParent(o);
    if (!o || !GetMenu(o) || slot154(o) >= 0) return 0;
    GetWindowThreadProcessId(o, &pid);
    if (pid != GetCurrentProcessId()) return 0;
    lock154();
    for (i = 0; i < MAX154 && g_sub154[i].h; i++) ;
    if (i < MAX154) g_sub154[i].h = o;
    unlock154();
    if (i == MAX154) return 0;
    uni = IsWindowUnicode(o); g_sub154[i].uni = uni;
    g_sub154[i].old = (WNDPROC)(ULONG_PTR)(uni ? GetWindowLongPtrW(o, -4) : GetWindowLongPtrA(o, -4));
    if (uni) SetWindowLongPtrW(o, -4 /* GWLP_WNDPROC */, (LONG_PTR)proc154); else SetWindowLongPtrA(o, -4, (LONG_PTR)proc154);
    *r = wide ? DefWindowProcW(h, m, w, l) : DefWindowProcA(h, m, w, l);
    if (IsWindow(o) && (WNDPROC)(ULONG_PTR)(uni ? GetWindowLongPtrW(o, -4) : GetWindowLongPtrA(o, -4)) == proc154) {
        if (uni) SetWindowLongPtrW(o, -4 /* GWLP_WNDPROC */, (LONG_PTR)g_sub154[i].old); else SetWindowLongPtrA(o, -4, (LONG_PTR)g_sub154[i].old);
    }
    rexsh_menu_unfit(&g_sub154[i].fit, NULL);
    g_sub154[i].h = NULL;
    return 1;
}
