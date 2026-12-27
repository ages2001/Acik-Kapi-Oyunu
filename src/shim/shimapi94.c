/*
 * RetroExtender - REXSHIM: rectangle functions that take a NULL pointer.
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
 * USER32's rectangle helpers of Windows NT 4.0 and later return FALSE for a
 * NULL rectangle; NT 3.x's write through it.  Measured: Notepad++ 8.9.9.1 on
 * NT 3.1 stopped with "Exception On WM_CREATE: Access violation" -
 * SetRectEmpty(NULL) from the ReactOS common controls (USER32+0x9ED1).
 * On NT 3.x these take their place, the same results otherwise.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

static int nt3x94(void)
{
    DWORD v = GetVersion();
    return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3;
}

REXAPI BOOL WINAPI rex_SetRectEmpty(LPRECT r)
{
    if (!r) return FALSE;
    r->left = r->top = r->right = r->bottom = 0;
    return TRUE;
}
REXAPI BOOL WINAPI rex_SetRect(LPRECT r, int l, int t, int rt, int b)
{
    if (!r) return FALSE;
    r->left = l; r->top = t; r->right = rt; r->bottom = b;
    return TRUE;
}
REXAPI BOOL WINAPI rex_CopyRect(LPRECT d, const RECT *s)
{
    if (!d || !s) return FALSE;
    *d = *s;
    return TRUE;
}
REXAPI BOOL WINAPI rex_IsRectEmpty(const RECT *r)
{
    if (!r) return TRUE;
    return r->left >= r->right || r->top >= r->bottom;
}
REXAPI BOOL WINAPI rex_InflateRect(LPRECT r, int dx, int dy)
{
    if (!r) return FALSE;
    r->left -= dx; r->top -= dy; r->right += dx; r->bottom += dy;
    return TRUE;
}
REXAPI BOOL WINAPI rex_OffsetRect(LPRECT r, int dx, int dy)
{
    if (!r) return FALSE;
    r->left += dx; r->top += dy; r->right += dx; r->bottom += dy;
    return TRUE;
}
REXAPI BOOL WINAPI rex_EqualRect(const RECT *a, const RECT *b)
{
    if (!a || !b) return FALSE;
    return a->left == b->left && a->top == b->top && a->right == b->right && a->bottom == b->bottom;
}
REXAPI BOOL WINAPI rex_PtInRect(const RECT *r, POINT p)
{
    if (!r) return FALSE;
    return p.x >= r->left && p.x < r->right && p.y >= r->top && p.y < r->bottom;
}
REXAPI BOOL WINAPI rex_IntersectRect(LPRECT d, const RECT *a, const RECT *b)
{
    RECT t;
    if (!d || !a || !b) return FALSE;
    if (rex_IsRectEmpty(a) || rex_IsRectEmpty(b) || a->left >= b->right || b->left >= a->right ||
        a->top >= b->bottom || b->top >= a->bottom) { rex_SetRectEmpty(d); return FALSE; }
    t.left = a->left > b->left ? a->left : b->left;
    t.top = a->top > b->top ? a->top : b->top;
    t.right = a->right < b->right ? a->right : b->right;
    t.bottom = a->bottom < b->bottom ? a->bottom : b->bottom;
    *d = t;
    return TRUE;
}
REXAPI BOOL WINAPI rex_UnionRect(LPRECT d, const RECT *a, const RECT *b)
{
    RECT t;
    if (!d || !a || !b) return FALSE;
    if (rex_IsRectEmpty(a)) { if (rex_IsRectEmpty(b)) { rex_SetRectEmpty(d); return FALSE; } *d = *b; return TRUE; }
    if (rex_IsRectEmpty(b)) { *d = *a; return TRUE; }
    t.left = a->left < b->left ? a->left : b->left;
    t.top = a->top < b->top ? a->top : b->top;
    t.right = a->right > b->right ? a->right : b->right;
    t.bottom = a->bottom > b->bottom ? a->bottom : b->bottom;
    *d = t;
    return TRUE;
}

/* the names REXSHIM takes over on NT 3.x (rexhost.h's rexh_rect says the same at install time) */
int rexsh_rect_override(const char *name)
{
    static const char *const n[] = { "SetRectEmpty", "SetRect", "CopyRect", "IsRectEmpty", "InflateRect",
                                     "OffsetRect", "EqualRect", "PtInRect", "IntersectRect", "UnionRect" };
    int i;
    if (!nt3x94()) return 0;
    for (i = 0; i < (int)(sizeof n / sizeof n[0]); i++) if (!rexl_ncmp(name, n[i])) return 1;
    return 0;
}

/* ---- the strip beside the tabs of a tab control (NT 3.x) ----
 * The ReactOS tab control answers WM_ERASEBKGND without painting: the
 * strip right of the last tab stayed black on NT 3.1 (Notepad++'s tab bar).
 * Windows' tab control shows the button face there.  REXCORE calls
 * RexTabFix for each SysTabControl32 a program creates. */
typedef LRESULT (CALLBACK *RX94_SUB)(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
REXAPI BOOL WINAPI rex_SetWindowSubclass(HWND w, RX94_SUB fn, UINT_PTR id, DWORD_PTR ref);    /* shimapi19.c */
REXAPI BOOL WINAPI rex_RemoveWindowSubclass(HWND w, RX94_SUB fn, UINT_PTR id);
REXAPI BOOL WINAPI rex_GetWindowSubclass(HWND w, RX94_SUB fn, UINT_PTR id, DWORD_PTR *ref);
REXAPI LRESULT WINAPI rex_DefSubclassProc(HWND w, UINT m, WPARAM wp, LPARAM lp);
static LRESULT CALLBACK tab94(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref)
{
    (void)id; (void)ref;
    if (m == WM_ERASEBKGND && w) {
        RECT rc; HBRUSH b = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
        GetClientRect(h, &rc);
        FillRect((HDC)w, &rc, b);
        DeleteObject(b);
        return 1;
    }
    if (m == WM_NCDESTROY) rex_RemoveWindowSubclass(h, tab94, 94);
    return rex_DefSubclassProc(h, m, w, l);
}
/* ---- the selection field of a ComboBoxEx (NT 3.x) ----
 * The ComboBoxEx draws its item's icon centred in the rectangle of
 * WM_DRAWITEM; for the selection field NT 3.x gives a rectangle taller than
 * lower than the field the combo box shows (and clips to it), so the icon
 * came out cut off (7-Zip's address bar on NT 3.1).  The rectangle becomes
 * the whole field: the combo box's client area when closed.  (The field was
 * too low because of what CB_SETITEMHEIGHT means there - shimapi152.c puts
 * that right now, this is for one that is still lower than an icon.) */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
static LRESULT CALLBACK cbx94(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref)
{
    (void)id; (void)ref;
    if (m == WM_DRAWITEM && l) {
        DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)l;
        if (d->CtlType == ODT_COMBOBOX && (d->itemState & 0x1000 /* ODS_COMBOBOXEDIT */ || d->itemID == (UINT)-1)) {
            RECT cr;
            GetClientRect(d->hwndItem, &cr);
            /* measured on NT 3.1 (7-Zip): item 3..13, field 0..16 - the icon
             * (16) was centred into 10 lines and cut by the clip region */
            if (d->rcItem.bottom - d->rcItem.top < 16 && d->rcItem.bottom - d->rcItem.top < cr.bottom - cr.top) {
                d->rcItem.top = cr.top; d->rcItem.bottom = cr.bottom;
                SelectClipRgn(d->hDC, NULL);
            }
        }
    }
    if (m == WM_NCDESTROY) rex_RemoveWindowSubclass(h, cbx94, 95);
    return rex_DefSubclassProc(h, m, w, l);
}
/* ---- the static styles of Windows 95 (NT 3.x) ----
 * SS_OWNERDRAW (0x0D) and the etched lines and frame (SS_ETCHEDHORZ 0x10,
 * SS_ETCHEDVERT 0x11, SS_ETCHEDFRAME 0x12) came with Windows 95 / NT 4.0:
 * NT 3.x's static control draws nothing for them (measured on NT 3.1:
 * PuTTY's configuration panel title, an SS_OWNERDRAW static its dialog
 * draws in WM_DRAWITEM, was not there).  The owner gets WM_DRAWITEM with
 * ODT_STATIC; the etched ones are drawn as Windows draws them. */
static void etch94(HDC dc, int x0, int y0, int x1, int y1)
{
    HPEN sh = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_BTNSHADOW)), hi = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_BTNHIGHLIGHT));
    HGDIOBJ o = SelectObject(dc, sh);
    MoveToEx(dc, x0, y0, NULL); LineTo(dc, x1, y1);
    SelectObject(dc, hi);
    if (y0 == y1) { MoveToEx(dc, x0, y0 + 1, NULL); LineTo(dc, x1, y1 + 1); }
    else { MoveToEx(dc, x0 + 1, y0, NULL); LineTo(dc, x1 + 1, y1); }
    SelectObject(dc, o); DeleteObject(sh); DeleteObject(hi);
}
/* the text of an SS_OWNERDRAW static: NT 3.x keeps none for the types it does
 * not know (measured: WM_GETTEXT answers 0 characters for type 0x0D) */
static LRESULT def94(HWND h, UINT m, WPARAM w, LPARAM l)
{
    return IsWindowUnicode(h) ? DefWindowProcW(h, m, w, l) : DefWindowProcA(h, m, w, l);
}
static void paint94(HWND h, DWORD t)
{
    PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT rc;
    GetClientRect(h, &rc);
    if (t == 0x0D) {
        DRAWITEMSTRUCT d; HWND par = GetParent(h);
        memset(&d, 0, sizeof d);
        d.CtlType = 5 /* ODT_STATIC */; d.CtlID = (UINT)GetDlgCtrlID(h); d.itemAction = ODA_DRAWENTIRE;
        d.itemState = IsWindowEnabled(h) ? 0 : ODS_DISABLED; d.hwndItem = h; d.hDC = dc; d.rcItem = rc;
        if (par) SendMessageA(par, WM_DRAWITEM, (WPARAM)d.CtlID, (LPARAM)&d);
    } else if (t == 0x10) etch94(dc, rc.left, rc.top, rc.right, rc.top);
    else if (t == 0x11) etch94(dc, rc.left, rc.top, rc.left, rc.bottom);
    else {
        etch94(dc, rc.left, rc.top, rc.right - 1, rc.top);            /* top, then left */
        etch94(dc, rc.left, rc.top, rc.left, rc.bottom - 1);
        etch94(dc, rc.left, rc.bottom - 2, rc.right - 1, rc.bottom - 2);
        etch94(dc, rc.right - 2, rc.top, rc.right - 2, rc.bottom - 1);
    }
    EndPaint(h, &ps);
}
static LRESULT CALLBACK sta94(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref)
{
    DWORD t = (DWORD)ref;
    (void)id;
    if (m == WM_PAINT) { paint94(h, t); return 0; }
    if (m == WM_ERASEBKGND && t == 0x0D) return 1;               /* the owner paints it all */
    if (m == WM_SETTEXT || m == WM_ENABLE) InvalidateRect(h, NULL, TRUE);
    if (t == 0x0D && (m == WM_SETTEXT || m == WM_GETTEXT || m == WM_GETTEXTLENGTH)) return def94(h, m, w, l);
    if (m == WM_NCDESTROY) rex_RemoveWindowSubclass(h, sta94, 96);
    return rex_DefSubclassProc(h, m, w, l);
}
/* A static that gets one of these types later (SetWindowLong: the labels of
 * CrystalDiskInfo and CrystalDiskMark are made as plain text and become
 * SS_OWNERDRAW when the program lays its window out; they were not there).
 * Before the style is set: the text, in t; -1: nothing to do here. */
/* ... The line of a wizard page is often a black frame one unit high with a sunken edge (SS_BLACKFRAME | SS_SUNKEN): the edge
 * is all there is to see of it, and that is an etched line.  NT 3.x knows no SS_SUNKEN and drew a thick black one (the
 * pages of InstallShield 6 set the style when they come up). */
static DWORD type94(HWND h, DWORD st)
{
    DWORD t = st & 0x1F; RECT r;
    if ((st & 0x1000 /* SS_SUNKEN */) && t >= 4 && t <= 9 && GetWindowRect(h, &r)) {
        if (r.bottom - r.top <= 2) return 0x10;
        if (r.right - r.left <= 2) return 0x11;
    }
    return t;
}
static int own94(DWORD st) { st &= 0x1F; return st == 0x0D || (st >= 0x10 && st <= 0x12); }
int rexsh_static_pre(HWND h, DWORD to, WCHAR *t, int cap)
{
    char c[12]; DWORD_PTR ref; DWORD pid = 0;
    if (!nt3x94() || !h || GetClassNameA(h, c, sizeof c) != 6 || lstrcmpiA(c, "Static")) return -1;
    to = type94(h, to);
    if (own94(to) == (rex_GetWindowSubclass(h, sta94, 96, &ref) != 0) && (!own94(to) || (to & 0x1F) == (DWORD)ref)) return -1;
    GetWindowThreadProcessId(h, &pid); if (pid != GetCurrentProcessId()) return -1;
    t[0] = 0; GetWindowTextW(h, t, cap); t[cap - 1] = 0;
    return 1;
}
void rexsh_static_type(HWND h, DWORD to, const WCHAR *t)
{
    to = type94(h, to);
    if (own94(to)) rex_SetWindowSubclass(h, sta94, 96, (DWORD_PTR)(to & 0x1F)); else rex_RemoveWindowSubclass(h, sta94, 96);
    if ((to & 0x1F) != 3 && (to & 0x1F) != 0x0E) SetWindowTextW(h, t);         /* (an icon's or a bitmap's "text" names a resource) */
    InvalidateRect(h, NULL, TRUE);
}
/* Classes a program builds on the system's "STATIC" (GetClassInfo, its own
 * procedure in front: the Label of Windows Forms, TStaticText of the VCL):
 * their windows are not of class "Static", so the procedure GetClassInfo
 * answers on NT 3.x is this one, which knows the later types and hands the
 * rest to the system's (measured on NT 3.1: a Windows Forms Label is an
 * SS_OWNERDRAW static, its text was empty and nothing was drawn). */
static WNDPROC g_st94[2];
int rexsh_static_super(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r);     /* shimapi143.c: SS_NOTIFY, text styles */
static LRESULT super94(HWND h, UINT m, WPARAM w, LPARAM l, int uni)
{
    DWORD t = (DWORD)GetWindowLongA(h, GWL_STYLE) & 0x1F; LRESULT r;
    if ((m == WM_PAINT || m == WM_NCHITTEST || m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) && rexsh_static_super(h, m, w, l, &r)) return r;
    if (t == 0x0D || (t >= 0x10 && t <= 0x12)) {
        switch (m) {
        case WM_PAINT: paint94(h, t); return 0;
        case WM_ERASEBKGND: if (t == 0x0D) return 1; break;
        case WM_SETTEXT: case WM_ENABLE: InvalidateRect(h, NULL, TRUE); if (m == WM_ENABLE) break;
            /* fall through */
        case WM_NCCREATE: case WM_GETTEXT: case WM_GETTEXTLENGTH:
            return uni ? DefWindowProcW(h, m, w, l) : DefWindowProcA(h, m, w, l);
        }
    }
    return uni ? CallWindowProcW(g_st94[1], h, m, w, l) : CallWindowProcA(g_st94[0], h, m, w, l);
}
static LRESULT CALLBACK super94a(HWND h, UINT m, WPARAM w, LPARAM l) { return super94(h, m, w, l, 0); }
static LRESULT CALLBACK super94w(HWND h, UINT m, WPARAM w, LPARAM l) { return super94(h, m, w, l, 1); }
ULONG_PTR rexsh_wndproc_unthunk(ULONG_PTR p);     /* shimapi80.c */
/* the procedure GetClassInfo(Ex)A/W answers for one it got from the system */
ULONG_PTR rexsh_class_proc(ULONG_PTR p, int uni)
{
    p = rexsh_wndproc_unthunk(p);
    if (!p || !nt3x94()) return p;
    if (!g_st94[0] || !g_st94[1]) {
        WNDCLASSA a; WNDCLASSW w;
        memset(&a, 0, sizeof a); memset(&w, 0, sizeof w);
        if (GetClassInfoA(NULL, "STATIC", &a)) g_st94[0] = a.lpfnWndProc;
        if (GetClassInfoW(NULL, L"STATIC", &w)) g_st94[1] = w.lpfnWndProc;
        if (!g_st94[0] || !g_st94[1]) return p;
    }
    if (p == (ULONG_PTR)g_st94[uni ? 1 : 0]) return uni ? (ULONG_PTR)super94w : (ULONG_PTR)super94a;
    return p;
}
REXAPI BOOL WINAPI rex_RexTabFix(HWND h)
{
    char c[32], pc[32]; HWND par;
    if (!nt3x94() || !h || !GetClassNameA(h, c, sizeof c)) return FALSE;
    if (!lstrcmpiA(c, "Static")) {
        DWORD t = type94(h, (DWORD)GetWindowLongA(h, GWL_STYLE));
        if (t == 0x0D || t == 0x10 || t == 0x11 || t == 0x12) {
            /* NT 3.x stores the type in the low 4 bits only: keep it here */
            return rex_SetWindowSubclass(h, sta94, 96, (DWORD_PTR)t);
        }
        return FALSE;
    }
    if (!lstrcmpiA(c, "ComboBox") && (par = GetParent(h)) != NULL && GetClassNameA(par, pc, sizeof pc) && !lstrcmpiA(pc, "ComboBoxEx32"))
        return rex_SetWindowSubclass(par, cbx94, 95, 0);
    if (lstrcmpiA(c, "SysTabControl32")) return FALSE;
    return rex_SetWindowSubclass(h, tab94, 94, 0);
}
