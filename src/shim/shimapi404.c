/*
 * shimapi404.c - RetroExtender shim, batch 404: what an edit field is asked
 *                since Windows 95
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * EM_GETLIMITTEXT, EM_GETMARGINS, EM_POSFROMCHAR and EM_CHARFROMPOS are
 * unknown to the edit field of Windows NT 3.1, which answers 0.  Programs
 * take the 0 for what it says: Eclipse's SWT cuts every text it sets to the
 * limit, so all its text fields stayed empty (seen: the folder and the
 * explanation in "Select a directory as workspace").
 *
 * The answers here come from what the field does know: the limit is noted
 * when it is set (EM_LIMITTEXT, CB_LIMITTEXT), the places of characters are
 * counted from its lines, its rectangle, its font and its tab stops.  The
 * system's own edit field is asked once which of the messages it has, so a
 * later one keeps its own answers.
 *
 * Margins cannot be set there (EM_SETMARGINS is ignored and says nothing);
 * EM_GETMARGINS answers 0, which is what they are.
 *
 * EM_SETRECT and EM_SETRECTNP with no rectangle: the text fills the field
 * again (Inno Setup 6.5 does it for each of its memos).  NT 3.x and 4.0 read
 * from address 0 there (seen on NT 3.51), so the field gets the rectangle.
 */
#include <windows.h>
#include "rex.h"
int rexsh_cmpia(LPCSTR a, LPCSTR b);            /* shimhost.h */
#define lstrcmpiA(a, b) rexsh_cmpia(a, b)

#define RX_EM_GETLIMITTEXT 0x00D5
#define RX_EM_POSFROMCHAR  0x00D6
#define RX_EM_CHARFROMPOS  0x00D7
#ifndef EM_GETFIRSTVISIBLELINE
#define EM_GETFIRSTVISIBLELINE 0x00CE
#endif
static const char g_lim404[] = "RexEditLimit";

/* Has the system's own edit field these messages?  bit 0: the limit, bit 1: places */
static int has404(void)
{
    static int st = -1;
    if (st < 0) {
        HWND e = CreateWindowA("EDIT", "ab", WS_POPUP, 0, 0, 100, 30, NULL, NULL, GetModuleHandleA(NULL), NULL); int r = 0;
        if (!e) return 3;                                       /* not known: leave the system's answers */
        SendMessageA(e, EM_LIMITTEXT, 77, 0);
        if (SendMessageA(e, RX_EM_GETLIMITTEXT, 0, 0) == 77) r |= 1;
        if (SendMessageA(e, RX_EM_POSFROMCHAR, 1, 0)) r |= 2;
        DestroyWindow(e); st = r;
    }
    return st;
}
/* an edit field, or a class made from it (its name says so: "Edit",
 * "WindowsForms10.EDIT.app...", "TEdit", "TMemo", "ThunderRT6TextBox");
 * RichEdit has answers of its own */
static int edit404(HWND h)
{
    char c[80]; int i;
    c[0] = 0; if (!GetClassNameA(h, c, sizeof c)) return 0;
    CharUpperA(c);
    for (i = 0; c[i]; i++) if (c[i] == 'R' && c[i + 1] == 'I' && c[i + 2] == 'C' && c[i + 3] == 'H') return 0;
    for (i = 0; c[i]; i++) {
        if (c[i] == 'E' && c[i + 1] == 'D' && c[i + 2] == 'I' && c[i + 3] == 'T') return 1;
        if (c[i] == 'M' && c[i + 1] == 'E' && c[i + 2] == 'M' && c[i + 3] == 'O') return 1;
        if (c[i] == 'T' && c[i + 1] == 'E' && c[i + 2] == 'X' && c[i + 3] == 'T' && c[i + 4] == 'B' && c[i + 5] == 'O' && c[i + 6] == 'X') return 1;
    }
    return 0;
}
/* the field's text as Windows' own code counts it */
static WCHAR *text404(HWND h, int *n)
{
    int k = GetWindowTextLengthW(h); WCHAR *t = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(k + 2) * sizeof(WCHAR));
    if (!t) return NULL;
    t[0] = 0; k = GetWindowTextW(h, t, k + 1); t[k] = 0;
    if (GetWindowLongA(h, GWL_STYLE) & ES_PASSWORD) {
        WCHAR p = (WCHAR)SendMessageW(h, EM_GETPASSWORDCHAR, 0, 0); int i;
        if (p) for (i = 0; i < k; i++) t[i] = p;
    }
    *n = k; return t;
}
/* (GetTabbedTextExtent of NT 3.1 leaves a tab at the end out: counted here,
 * with the tab stops an edit field has, every 8 average characters) */
static int wide404(HDC dc, const WCHAR *t, int n)
{
    SIZE z; TEXTMETRICA tm; int i, a, x = 0, tab = 0;
    for (i = a = 0; i <= n; i++) {
        if (i < n && t[i] != '\t') continue;
        if (i > a && GetTextExtentPointW(dc, t + a, i - a, &z)) x += (int)z.cx;
        if (i == n) break;
        if (!tab) { GetTextMetricsA(dc, &tm); tab = 8 * (int)tm.tmAveCharWidth; if (tab <= 0) tab = 64; }
        x = (x / tab + 1) * tab; a = i + 1;
    }
    return x;
}
typedef struct { HDC dc; HFONT was; RECT r; int ht, multi, first, nt, scroll; WCHAR *t; } E404;
static int open404(HWND h, E404 *e)
{
    TEXTMETRICA tm; HFONT f; LONG s = GetWindowLongA(h, GWL_STYLE);
    e->t = text404(h, &e->nt); if (!e->t) return 0;
    e->dc = GetDC(h); f = (HFONT)SendMessageW(h, WM_GETFONT, 0, 0); e->was = f ? (HFONT)SelectObject(e->dc, f) : NULL;
    GetTextMetricsA(e->dc, &tm); e->ht = tm.tmHeight ? (int)tm.tmHeight : 1; e->multi = (s & ES_MULTILINE) != 0;
    SetRectEmpty(&e->r); SendMessageW(h, EM_GETRECT, 0, (LPARAM)&e->r); if (IsRectEmpty(&e->r)) GetClientRect(h, &e->r);
    e->first = (int)SendMessageW(h, EM_GETFIRSTVISIBLELINE, 0, 0);
    e->scroll = e->multi && (s & WS_HSCROLL) ? GetScrollPos(h, SB_HORZ) : 0;
    return 1;
}
static void close404(HWND h, E404 *e)
{
    if (e->was) SelectObject(e->dc, e->was);
    ReleaseDC(h, e->dc); HeapFree(GetProcessHeap(), 0, e->t);
}
/* where a line's text starts */
static int left404(HWND h, E404 *e, const WCHAR *t, int n)
{
    LONG s = GetWindowLongA(h, GWL_STYLE) & 3; int w;
    if (!e->multi || !s) return (int)e->r.left - e->scroll;
    w = (int)(e->r.right - e->r.left) - wide404(e->dc, t, n); if (w < 0) w = 0;
    return (int)e->r.left + (s == ES_CENTER ? w / 2 : w);
}
static LRESULT pos404(HWND h, WPARAM ch)
{
    E404 e; int x, y, ln, li, n; LRESULT r;
    if (!open404(h, &e)) return -1;
    if ((int)ch < 0 || (int)ch > e.nt || ((int)ch == e.nt && !e.nt)) { close404(h, &e); return -1; }
    if (!e.multi) {                                             /* the "first line" of a single line is its first character in view */
        int f = e.first < 0 || e.first > e.nt ? 0 : e.first;
        x = (int)e.r.left + ((int)ch >= f ? wide404(e.dc, e.t + f, (int)ch - f) : -wide404(e.dc, e.t + ch, f - (int)ch)); y = (int)e.r.top;
    } else {
        ln = (int)SendMessageW(h, EM_LINEFROMCHAR, ch, 0); li = (int)SendMessageW(h, EM_LINEINDEX, (WPARAM)ln, 0); if (li < 0 || li > (int)ch) li = (int)ch;
        n = (int)SendMessageW(h, EM_LINELENGTH, (WPARAM)li, 0); if (n > e.nt - li) n = e.nt - li;
        x = left404(h, &e, e.t + li, n) + wide404(e.dc, e.t + li, (int)ch - li); y = (int)e.r.top + (ln - e.first) * e.ht;
    }
    close404(h, &e); r = MAKELONG((WORD)(short)x, (WORD)(short)y);
    return r;
}
static LRESULT chr404(HWND h, LPARAM l)
{
    E404 e; int x = (short)LOWORD(l), y = (short)HIWORD(l), ln = 0, li, n, i, x0, lines; RECT c;
    GetClientRect(h, &c); if (x < 0 || y < 0 || x >= c.right || y >= c.bottom) return -1;
    if (!open404(h, &e)) return -1;
    if (!e.multi) { li = e.first < 0 || e.first > e.nt ? 0 : e.first; n = e.nt - li; x0 = (int)e.r.left; }
    else {
        lines = (int)SendMessageW(h, EM_GETLINECOUNT, 0, 0); ln = e.first + (y - (int)e.r.top) / e.ht; if (ln >= lines) ln = lines - 1; if (ln < 0) ln = 0;
        li = (int)SendMessageW(h, EM_LINEINDEX, (WPARAM)ln, 0); if (li < 0 || li > e.nt) li = e.nt;
        n = (int)SendMessageW(h, EM_LINELENGTH, (WPARAM)li, 0); if (n > e.nt - li) n = e.nt - li;
        x0 = left404(h, &e, e.t + li, n);
    }
    for (i = 0; i < n; i++) {                                   /* the nearer side of the character under the point */
        int a = wide404(e.dc, e.t + li, i), b = wide404(e.dc, e.t + li, i + 1);
        if (x - x0 < a + (b - a + 1) / 2) break;
    }
    close404(h, &e);
    return MAKELONG((WORD)(li + i), (WORD)ln);
}
void rexsh_editrect(HWND h, UINT m, LPARAM *l, RECT *r, int sys)       /* sys: USER32's own procedure gets it (a "TRichEditViewer" can be one) */
{
    static int old = -1; DWORD v;
    if (old < 0) { v = GetVersion(); old = LOBYTE(LOWORD(v)) < 5; }
    if (*l || !old || (m != EM_SETRECT && m != EM_SETRECTNP) || !(GetWindowLongA(h, GWL_STYLE) & ES_MULTILINE) || (!sys && !edit404(h)) || !GetClientRect(h, r)) return;
    if (GetWindowLongA(h, GWL_STYLE) & WS_BORDER) InflateRect(r, -GetSystemMetrics(SM_CXBORDER), -GetSystemMetrics(SM_CYBORDER));
    if (r->right <= r->left) r->right = r->left + 1;
    if (r->bottom <= r->top) r->bottom = r->top + 1;
    *l = (LPARAM)r;
}
/* called for every message a program sends (shimapi22.c, Windows below 4.0); 1: answered */
int rexsh_editmsg(HWND h, UINT m, WPARAM w, LPARAM l, LRESULT *r)
{
    HWND e = h; HANDLE p;
    if (m == EM_LIMITTEXT || m == CB_LIMITTEXT) {
        if (m == CB_LIMITTEXT) e = GetWindow(h, GW_CHILD);
        if (e && edit404(e) && !(has404() & 1)) SetPropA(e, g_lim404, (HANDLE)(ULONG_PTR)(w && w < 0x7FFFFFFEUL ? w : 0x7FFFFFFEUL));
        return 0;                                               /* and the field itself is told, too */
    }
    if (m == RX_EM_GETLIMITTEXT) {
        if ((has404() & 1) || !edit404(h)) return 0;
        p = GetPropA(h, g_lim404);
        *r = p ? (LRESULT)(ULONG_PTR)p : 30000;                 /* what a field starts with */
        return 1;
    }
    if (m != RX_EM_POSFROMCHAR && m != RX_EM_CHARFROMPOS) return 0;
    if ((has404() & 2) || !edit404(h)) return 0;
    *r = m == RX_EM_POSFROMCHAR ? pos404(h, w) : chr404(h, l);
    return 1;
}

/* A field that is made without a size, gets its text and a selection and is
 * given its place afterwards (SWT's Spinner): NT 3.x shows the caret by moving
 * the text out of the field and leaves it there when there is room - the
 * number was not to be seen (SwtT, seen on NT 3.1).  Later systems move it for
 * EM_SCROLLCARET only.  Each time such a field gets another size, the text
 * starts at the left again, unless the caret needs it otherwise. */
typedef LRESULT (CALLBACK *SUB404)(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
BOOL WINAPI rex_SetWindowSubclass(HWND h, SUB404 p, UINT_PTR id, DWORD_PTR data);
BOOL WINAPI rex_RemoveWindowSubclass(HWND h, SUB404 p, UINT_PTR id);
LRESULT WINAPI rex_DefSubclassProc(HWND h, UINT m, WPARAM w, LPARAM l);
static LRESULT CALLBACK grow404(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data)
{
    LRESULT r = rex_DefSubclassProc(h, m, w, l); RECT c; DWORD s;
    (void)id; (void)data;
    if (m == WM_SIZE && GetClientRect(h, &c) && c.right >= 12) {
        if (SendMessageA(h, EM_GETFIRSTVISIBLELINE, 0, 0) > 0) {
            s = (DWORD)SendMessageA(h, EM_GETSEL, 0, 0);
            SendMessageA(h, EM_SETSEL, 0, 0); SendMessageA(h, EM_SETSEL, LOWORD(s), HIWORD(s)); InvalidateRect(h, NULL, TRUE);
        }
    }
    if (m == WM_NCDESTROY) rex_RemoveWindowSubclass(h, grow404, 404);
    return r;
}
/* The same difference as below (rexsh_editlow) without any EM_SETRECT: a
 * multi-line field that is too low for a line and the four pixels NT 3.x keeps
 * free on every side has no line from the start.  Measured on NT 3.1 with
 * HWiNFO32: its fields are multi-line ones, 18 pixels high inside, font 13 high
 * - all of them empty, only the two lines high "L3" showed its text; Windows
 * NT 4.0 shows them all.  Looked at when it is made and each time it gets
 * another size or font. */
void rexsh_editlow(HWND h, UINT m, LPARAM l);
static LRESULT CALLBACK low404(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data)
{
    LRESULT r = rex_DefSubclassProc(h, m, w, l); RECT c;
    (void)id; (void)data;
    if ((m == WM_SIZE || m == WM_SETFONT) && GetClientRect(h, &c) && c.bottom > 0) rexsh_editlow(h, EM_SETRECT, (LPARAM)&c);
    if (m == WM_NCDESTROY) rex_RemoveWindowSubclass(h, low404, 405);
    return r;
}
void rexsh_edit_new(HWND h)                                     /* RexCtlFix (shimapi143.c): NT 3.x, a control was made */
{
    RECT c;
    if (!GetClientRect(h, &c)) return;
    if (GetWindowLongA(h, GWL_STYLE) & ES_MULTILINE) {
        if (c.bottom >= 40) return;
        rex_SetWindowSubclass(h, low404, 405, 0);
        if (c.bottom > 0) rexsh_editlow(h, EM_SETRECT, (LPARAM)&c);
        return;
    }
    if (c.right >= 12) return;
    rex_SetWindowSubclass(h, grow404, 404, 0);
}

static BOOL CALLBACK each404(HWND h, LPARAM l)
{ char c[8]; (void)l; if ((GetWindowLongA(h, GWL_STYLE) & ES_MULTILINE) && GetClassNameA(h, c, sizeof c) == 4 && !lstrcmpiA(c, "Edit")) rexsh_edit_new(h); return TRUE; }
void rexsh_dlgedits(HWND dlg) { DWORD v = GetVersion(); if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) == 3) EnumChildWindows(dlg, each404, 0); }      /* the fields of a dialog template (shimapi25.c) */

/* EM_SETRECT, EM_SETRECTNP: NT 3.x takes four pixels off every side of the
 * rectangle, and when less than one line of the font is left there is no line
 * at all - the field has a text and shows nothing (measured on NT 3.1: a field
 * 23 pixels high, Arial 19; Longboard's address field stayed empty).  Later
 * systems show the line.  The rectangle is given again as much higher as one
 * line needs, above and below. */
void rexsh_editlow(HWND h, UINT m, LPARAM l)
{
    DWORD v = GetVersion(); RECT r, q; HDC d; HFONT f; HGDIOBJ o; TEXTMETRICA t; int g;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 3 || !l || IsBadReadPtr((void *)l, sizeof r) || !edit404(h)) return;
    r = *(RECT *)l; SetRectEmpty(&q);
    SendMessageA(h, EM_GETRECT, 0, (LPARAM)&q);
    if (q.bottom > q.top || r.bottom <= r.top || !(d = GetDC(h))) return;
    f = (HFONT)SendMessageA(h, WM_GETFONT, 0, 0); o = f ? SelectObject(d, f) : NULL;
    t.tmHeight = 0; GetTextMetricsA(d, &t);
    if (o) SelectObject(d, o);
    ReleaseDC(h, d);
    g = (int)t.tmHeight + 8 - (int)(r.bottom - r.top);
    if (g <= 0 || g > 64) return;
    r.top -= g / 2; r.bottom += g - g / 2;
    SendMessageA(h, m, 0, (LPARAM)&r);
}
