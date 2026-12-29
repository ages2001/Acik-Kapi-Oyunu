/*
 * shimapi143.c - RetroExtender shim, batch 143: the static control of
 *                Windows 95 on Windows NT 3.x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * NT 3.x's static control knows the types 0 ... 0Ch and SS_ICON.  What came
 * with Windows 95 / NT 4.0 is ignored there:
 *
 *   SS_BITMAP, SS_ENHMETAFILE, and the image a dialog template names for
 *   SS_ICON is taken by the system's own icon loader, which picks the first
 *   image of the icon whatever its size and depth (measured on NT 3.1:
 *   Rufus's 32-bit icon drawn on a black patch - with the mask of another
 *   image);
 *   SS_OWNERDRAW, SS_ETCHEDHORZ / VERT / FRAME (shimapi94.c draws them);
 *   SS_CENTERIMAGE for text (one line, centred vertically), SS_ENDELLIPSIS,
 *   SS_PATHELLIPSIS, SS_WORDELLIPSIS, SS_EDITCONTROL;
 *   SS_NOTIFY: a static control there is transparent to the mouse, so the
 *   links of "About" boxes could not be clicked.
 *
 * rexsh_static95() prepares one static control: called by REXCORE for the
 * ones a program creates (RexCtlFix) and by shimapi25.c for the ones of a
 * dialog template, before the program's WM_INITDIALOG.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI
#ifndef SS_NOTIFY
#define SS_NOTIFY 0x0100
#endif
#define S143_CENTER   0x0200                           /* SS_CENTERIMAGE */
#define S143_REALSIZE 0x0800                           /* SS_REALSIZEIMAGE */
#define S143_ELL      0xC000                           /* SS_ELLIPSISMASK */
#define S143_EDIT     0x2000                           /* SS_EDITCONTROL */

typedef LRESULT (CALLBACK *SUB143)(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
BOOL WINAPI rex_SetWindowSubclass(HWND w, SUB143 fn, UINT_PTR id, DWORD_PTR ref);     /* shimapi19.c */
BOOL WINAPI rex_RemoveWindowSubclass(HWND w, SUB143 fn, UINT_PTR id);
LRESULT WINAPI rex_DefSubclassProc(HWND w, UINT m, WPARAM wp, LPARAM lp);
HANDLE WINAPI rex_LoadImageA(HINSTANCE, LPCSTR, UINT, int, int, UINT);
HANDLE WINAPI rex_LoadImageW(HINSTANCE, LPCWSTR, UINT, int, int, UINT);
HICON WINAPI rex_LoadIconA(HINSTANCE, LPCSTR);
HICON WINAPI rex_LoadIconW(HINSTANCE, LPCWSTR);
int WINAPI rex_DrawTextW(HDC, LPCWSTR, int, LPRECT, UINT);
int rexsh_static_image(HWND h, UINT *m, WPARAM *w, LPARAM *l);                       /* shimapi74.c */
BOOL WINAPI rex_RexTabFix(HWND h);                                                    /* shimapi94.c */

static int nt3_143(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 4; }

static void paint143(HWND h, HDC dc, DWORD st)
{
    RECT r; WCHAR s[2048]; int n; UINT f; HFONT fo, o = NULL; HBRUSH b; HWND p = GetParent(h); DWORD t = st & 0x1F;
    GetClientRect(h, &r);
    f = t == 1 ? DT_CENTER : t == 2 ? DT_RIGHT : DT_LEFT;
    if (t != 0x0B) f |= DT_EXPANDTABS;
    if (t <= 2) f |= DT_WORDBREAK;
    if (t == 0x0B) f |= DT_SINGLELINE;                                        /* SS_SIMPLE */
    if (st & 0x80) f |= DT_NOPREFIX;
    if (t != 0x0B) {
        if (st & S143_CENTER) f |= DT_SINGLELINE | DT_VCENTER;
        if (st & S143_EDIT) f |= 0x2000;                                      /* DT_EDITCONTROL */
        switch (st & S143_ELL) {
        case 0x4000: f |= DT_SINGLELINE | 0x8000; break;                      /* DT_END_ELLIPSIS */
        case 0x8000: f |= DT_SINGLELINE | 0x4000; break;                      /* DT_PATH_ELLIPSIS */
        case 0xC000: f |= DT_SINGLELINE | 0x40000; break;                     /* DT_WORD_ELLIPSIS */
        }
        if (f & DT_SINGLELINE) f &= ~(UINT)DT_WORDBREAK;
    }
    fo = (HFONT)SendMessageA(h, WM_GETFONT, 0, 0);
    if (fo) o = (HFONT)SelectObject(dc, fo);
    b = (HBRUSH)SendMessageA(p ? p : h, WM_CTLCOLORSTATIC, (WPARAM)dc, (LPARAM)h);
    if (!b) b = (HBRUSH)DefWindowProcA(p ? p : h, WM_CTLCOLORSTATIC, (WPARAM)dc, (LPARAM)h);
    if (b && t != 0x0B) FillRect(dc, &r, b);
    n = GetWindowTextW(h, s, 2048);
    if (!IsWindowEnabled(h)) SetTextColor(dc, GetSysColor(COLOR_GRAYTEXT));
    if (n > 0) rex_DrawTextW(dc, s, n, &r, f);
    if (o) SelectObject(dc, o);
}
static LRESULT CALLBACK text143(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref)
{
    DWORD st = (DWORD)ref; LRESULT r;
    (void)id;
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc;
        if (w) { paint143(h, (HDC)w, st); return 0; }
        dc = BeginPaint(h, &ps);
        paint143(h, dc, st);
        EndPaint(h, &ps);
        return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_SETTEXT: case WM_ENABLE: case WM_SETFONT:
        /* the system's control paints itself at once, its way: not now */
        SetWindowLongA(h, GWL_STYLE, GetWindowLongA(h, GWL_STYLE) & ~WS_VISIBLE);
        r = rex_DefSubclassProc(h, m, w, l);
        SetWindowLongA(h, GWL_STYLE, GetWindowLongA(h, GWL_STYLE) | (st & 0x80000000UL ? WS_VISIBLE : 0));
        InvalidateRect(h, NULL, TRUE);
        return r;
    case WM_SHOWWINDOW:
        rex_SetWindowSubclass(h, text143, 143, (ref & 0x7FFFFFFFUL) | (w ? 0x80000000UL : 0));
        break;
    case WM_NCDESTROY: rex_RemoveWindowSubclass(h, text143, 143); break;
    }
    return rex_DefSubclassProc(h, m, w, l);
}
/* SS_ICON where the system draws every icon as 32 x 32 (NT 3.1, shimapi146.c):
 * the icon in its own size and with its alpha, the control as large as the
 * icon unless its style says otherwise, as Windows 95 does it */
int rexsh_icon_table(void);
int rexsh_icon_size(HICON h, int *w, int *hgt);
BOOL WINAPI rex_DrawIconEx(HDC dc, int x, int y, HICON ic, int cx, int cy, UINT step, HBRUSH bg, UINT fl);
static LRESULT CALLBACK icon143(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref)
{
    int cx, cy; HICON i; LRESULT r; DWORD st = (DWORD)GetWindowLongA(h, GWL_STYLE);
    (void)id; (void)ref;
    switch (m) {
    case 0x0170:                                                               /* STM_SETICON */
        r = rex_DefSubclassProc(h, m, w, l);
        if (w && !(st & (S143_CENTER | 0x40 /* SS_REALSIZECONTROL */)) && rexsh_icon_size((HICON)w, &cx, &cy))
            SetWindowPos(h, NULL, 0, 0, cx, cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(h, NULL, TRUE);
        return r;
    case WM_ERASEBKGND: case WM_PAINT:
        i = (HICON)rex_DefSubclassProc(h, 0x0171 /* STM_GETICON */, 0, 0);
        if (!i || !rexsh_icon_size(i, &cx, &cy)) break;
        if (m == WM_ERASEBKGND) return 1;
        {   PAINTSTRUCT ps; HDC dc = w ? (HDC)w : BeginPaint(h, &ps); RECT c; HWND p = GetParent(h); HBRUSH b; int x = 0, y = 0;
            GetClientRect(h, &c);
            b = (HBRUSH)SendMessageA(p ? p : h, WM_CTLCOLORSTATIC, (WPARAM)dc, (LPARAM)h);
            if (!b) b = (HBRUSH)DefWindowProcA(p ? p : h, WM_CTLCOLORSTATIC, (WPARAM)dc, (LPARAM)h);
            if (b) FillRect(dc, &c, b);
            if (st & 0x40) { cx = c.right; cy = c.bottom; }
            else if (st & S143_CENTER) { x = (c.right - cx) / 2; y = (c.bottom - cy) / 2; }
            rex_DrawIconEx(dc, x, y, i, cx, cy, 0, NULL, 3 /* DI_NORMAL */);
            if (!w) EndPaint(h, &ps);
            return 0; }
    case WM_NCDESTROY: rex_RemoveWindowSubclass(h, icon143, 145); break;
    }
    return rex_DefSubclassProc(h, m, w, l);
}
/* SS_NOTIFY: the control takes the mouse and tells its parent */
static LRESULT CALLBACK note143(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref)
{
    UINT code = 0xFFFF;
    (void)id; (void)ref;
    switch (m) {
    case WM_NCHITTEST: return HTCLIENT;
    case WM_LBUTTONDOWN: case WM_NCLBUTTONDOWN: code = 0; break;               /* STN_CLICKED */
    case WM_LBUTTONDBLCLK: case WM_NCLBUTTONDBLCLK: code = 1; break;           /* STN_DBLCLK */
    case WM_ENABLE: code = w ? 2 : 3; break;                                   /* STN_ENABLE, STN_DISABLE */
    case WM_NCDESTROY: rex_RemoveWindowSubclass(h, note143, 144); break;
    }
    if (code != 0xFFFF) {
        HWND p = GetParent(h);
        if (p) SendMessageA(p, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(h), code), (LPARAM)h);
        if (code < 2) return 0;
    }
    return rex_DefSubclassProc(h, m, w, l);
}

/* the same for a class built on "STATIC" (shimapi94.c's super94: the
 * TStaticText of the VCL, Windows Forms' Label): 1, the message is answered */
int rexsh_static_super(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r)
{
    DWORD st = (DWORD)GetWindowLongA(h, GWL_STYLE), t = st & 0x1F;
    (void)l;
    if (m == WM_PAINT && (t <= 2 || t == 0x0C) && (st & (S143_CENTER | S143_ELL | S143_EDIT))) {
        PAINTSTRUCT ps; HDC dc = w ? (HDC)w : BeginPaint(h, &ps);
        paint143(h, dc, st);
        if (!w) EndPaint(h, &ps);
        *r = 0;
        return 1;
    }
    if (!(st & SS_NOTIFY)) return 0;
    if (m == WM_NCHITTEST) { *r = HTCLIENT; return 1; }
    if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) {
        HWND p = GetParent(h);
        if (p) SendMessageA(p, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(h), m == WM_LBUTTONDOWN ? 0 : 1), (LPARAM)h);
        *r = 0;
        return 1;
    }
    return 0;
}

void rexsh_static_pic(HWND h);                                                  /* shimapi74.c */
/* name: the resource a template or CreateWindow names (a string or an ordinal), NULL when there is none */
int rexsh_static95(HWND h, HINSTANCE hi, const void *name, int wide)
{
    DWORD st, t; UINT m; WPARAM w; LPARAM l;
    if (!nt3_143() || !h) return 0;
    st = (DWORD)GetWindowLongA(h, GWL_STYLE); t = st & 0x1F;
    if (t == SS_ICON && rexsh_icon_table()) rex_SetWindowSubclass(h, icon143, 145, 0);
    if (t == SS_ICON && name && hi) {
        HICON i = NULL; int real = (st & S143_REALSIZE) != 0;
        if (((ULONG_PTR)name >> 16) == 0 || *(const char *)name) {
            if (real) i = (HICON)(wide ? rex_LoadImageW(hi, (LPCWSTR)name, IMAGE_ICON, 0, 0, 0) : rex_LoadImageA(hi, (LPCSTR)name, IMAGE_ICON, 0, 0, 0));
            else i = wide ? rex_LoadIconW(hi, (LPCWSTR)name) : rex_LoadIconA(hi, (LPCSTR)name);
        }
        if (i) SendMessageA(h, 0x0170 /* STM_SETICON */, (WPARAM)i, 0);
    } else if (t == 0x0E && name && hi) {                                      /* SS_BITMAP */
        HANDLE b = NULL;
        if (((ULONG_PTR)name >> 16) == 0 || *(const char *)name)
            b = wide ? rex_LoadImageW(hi, (LPCWSTR)name, IMAGE_BITMAP, 0, 0, 0) : rex_LoadImageA(hi, (LPCSTR)name, IMAGE_BITMAP, 0, 0, 0);
        if (b) { m = 0x0172 /* STM_SETIMAGE */; w = IMAGE_BITMAP; l = (LPARAM)b; rexsh_static_image(h, &m, &w, &l); SendMessageA(h, m, w, l); }
    } else if (t == 0x0E || t == 0x0F) rexsh_static_pic(h);
    else if (t == 0x0D || t == 0x10 || t == 0x11 || t == 0x12) {
        /* an SS_OWNERDRAW static: USER32 did not keep the text it was created with */
        if (rex_RexTabFix(h) && t == 0x0D && ((ULONG_PTR)name >> 16)) { if (wide) SetWindowTextW(h, (LPCWSTR)name); else SetWindowTextA(h, (LPCSTR)name); }
    }
    else if ((t <= 2 || t == 0x0C) && (st & (S143_CENTER | S143_ELL | S143_EDIT)))
        rex_SetWindowSubclass(h, text143, 143, (DWORD_PTR)((st & 0x7FFFFFFFUL) | (st & WS_VISIBLE ? 0x80000000UL : 0)));
    if (st & SS_NOTIFY) rex_SetWindowSubclass(h, note143, 144, 0);
    return 1;
}
void rexsh_combo_fix(HWND h);
void rexsh_edit_new(HWND h);
void rexsh_ownbutton(HWND h);
void rexsh_cdbutton(HWND h);
void rexsh_vbutton(HWND h);                                      /* shimapi441.c: command links, split buttons */
void rexsh_alignedit(HWND h);
/* A progress bar has a frame around its whole length: COMCTL32 gives it
 * WS_EX_STATICEDGE when it is made.  NT 3.x does not draw that, and nobody could
 * see how long the bar will get (the setup of PeaZip): WS_BORDER, as for other
 * controls with such an edge (REXCORE, shimapi25.c). */
void rexsh_progedge(HWND h)
{
    char c[24]; LONG st;
    if (!nt3_143() || !GetClassNameA(h, c, sizeof c) || lstrcmpiA(c, "msctls_progress32")) return;
    st = GetWindowLongA(h, GWL_STYLE);
    if (st & (WS_BORDER | WS_DLGFRAME)) return;
    SetWindowLongA(h, GWL_STYLE, st | WS_BORDER);
    SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}
/* REXCORE, after a program created a control or a window with a title bar on NT 3.x */
void rexsh_textfix(HWND h);
void rexsh_front_new(HWND h);
REXAPI BOOL WINAPI rex_RexCtlFix(HWND h, HINSTANCE hi, const void *title, BOOL wide)
{
    char c[32];
    if (!nt3_143()) { if (h) { rexsh_textfix(h); rexsh_vbutton(h); rexsh_cdbutton(h); rexsh_alignedit(h); } return FALSE; }        /* shimapi337.c, shimapi338.c */
    if (!h || !GetClassNameA(h, c, sizeof c)) return FALSE;
    rexsh_textfix(h);                                                   /* shimapi187.c: characters the system cannot draw */
    if (!(GetWindowLongA(h, GWL_STYLE) & WS_CHILD)) { rexsh_front_new(h); return FALSE; }       /* (a window with a title bar; shimapi345.c) */
    if (!lstrcmpiA(c, "Static")) return rexsh_static95(h, hi, title, wide);
    if (!lstrcmpiA(c, "Edit")) { rexsh_edit_new(h); rexsh_alignedit(h); }      /* shimapi404.c, shimapi338.c */
    if (!lstrcmpiA(c, "ComboBox")) rexsh_combo_fix(h);                         /* shimapi152.c */
    if (!lstrcmpiA(c, "Button")) { rexsh_vbutton(h); rexsh_ownbutton(h); rexsh_cdbutton(h); }    /* shimapi85.c, shimapi337.c */
    rexsh_progedge(h);
    return rex_RexTabFix(h);
}

/* ---- the static controls of a dialog template ---- */
static const WORD *skip143(const WORD *p) { if (*p == 0xFFFF) return p + 2; while (*p) p++; return p + 1; }
#define AL143(p, b) ((const WORD *)((const BYTE *)(b) + ((((const BYTE *)(p) - (const BYTE *)(b)) + 3) & ~(SIZE_T)3)))
/* walk the template; with a dialog h: prepare its static controls, else: is there one to prepare? */
int rexsh_dlgstatics(HWND h, HINSTANCE hi, const void *tmpl)
{
    const WORD *b = (const WORD *)tmpl, *p; int ex = b[0] == 1 && b[1] == 0xFFFF, n, i, any = 0; DWORD style; HWND c;
    if (!nt3_143() || !tmpl) return 0;
    if (ex) { style = *(const DWORD *)(b + 6); n = b[8]; p = b + 13; } else { style = *(const DWORD *)b; n = b[4]; p = b + 9; }
    p = skip143(p); p = skip143(p); p = skip143(p);
    if (style & DS_SETFONT) { p += ex ? 3 : 1; while (*p) p++; p++; }
    c = h ? GetWindow(h, GW_CHILD) : NULL;
    for (i = 0; i < n && i < 512; i++) {
        DWORD st; const WORD *cl, *ti; WORD id; int is = 0, k;
        p = AL143(p, b);
        st = *(const DWORD *)(ex ? p + 4 : p);
        id = ex ? p[10] : p[8];
        p += ex ? 12 : 9;
        cl = p; p = skip143(p); ti = p; p = skip143(p);
        p += 1 + (*p + 1) / 2;
        if (cl[0] == 0xFFFF) is = cl[1] == 0x0082;
        else { static const char sn[] = "static"; for (k = 0; sn[k] && (cl[k] | 0x20) == sn[k]; k++) ; is = !sn[k] && !cl[k]; }
        if (is) {
            DWORD t = st & 0x1F;
            if (((t == 3 || t == 0x0E) && *ti) || ((t == 0x0E || t == 0x0F) && rexsh_cc6()) || (t == 3 && rexsh_icon_table()) || t == 0x0D || (t >= 0x10 && t <= 0x12) || (st & SS_NOTIFY) ||
                ((t <= 2 || t == 0x0C) && (st & (S143_CENTER | S143_ELL | S143_EDIT)))) {
                any = 1;
                if (!h) return 1;
                if (c && (WORD)GetDlgCtrlID(c) == id)
                    rexsh_static95(c, hi, *ti == 0xFFFF ? (const void *)(ULONG_PTR)ti[1] : *ti ? (const void *)ti : NULL, 1);
            }
        }
        if (c) c = GetWindow(c, GW_HWNDNEXT);
    }
    return any;
}
