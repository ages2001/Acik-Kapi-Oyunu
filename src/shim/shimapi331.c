/*
 * shimapi331.c - RetroExtender shim, batch 331: where the pattern of an edit field begins
 * by ages2001
 *
 * A program answers WM_CTLCOLOREDIT / WM_CTLCOLORSTATIC of an edit field with a
 * brush, and the field paints its ground with it.  A brush made of a bitmap as
 * large as the field is how programs give it a frame or a piece of a picture
 * (CrystalDiskInfo and CrystalDiskMark).  The pattern begins at the corner of
 *
 *   the field             common controls 6, whose edit field such a program gets on
 *                         Windows XP and later (its manifest asks for them)
 *   the parent's window   USER32's own edit field: every NT before XP, and
 *                         Windows 98 (the same, measured there)
 *
 * so there the frame ran through the text (measured on Windows 2000: a tile of
 * 180 x 20 points, counted from the dialog's corner).  REXSHIM gives the field
 * the same pattern, begun so many points earlier that it starts at its corner.
 *
 * How: once a program has made a brush of a bitmap larger than 8 x 8 points, the
 * first such question to a window has its procedure called through par331, which
 * changes the answer.  The question is seen by the thunks round all window
 * procedures (shimapi80.c, Windows NT up to 4.0), elsewhere by a hook of the
 * thread.  Not by a hook on Windows NT 3.1: with one, an owner-drawn list with
 * strings asked its parent for the height of a line with an address of the
 * program instead of its own, and the system's side of the thread died of it
 * (the start page of Visual C# 2008: STATUS_PORT_DISCONNECTED).
 * Programs without that manifest are left alone: they were made for it.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

int rexsh_cc6(void);                                             /* shimapi74.c */
void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

static const char P_OLD[] = "RexEditPar", P_BR[] = "RexEditBr";
typedef struct { HBRUSH from, made; int w, h, dx, dy; } ED331;     /* the brush made for a field last, and of what */

static int on331(void)                                           /* a program for common controls 6 on an NT before XP, or on 95 / 98 / ME */
{
    static int r = -1; DWORD v = GetVersion();
    if (r < 0) r = ((v & 0x80000000UL) || (LOBYTE(LOWORD(v)) <= 5 && !(LOBYTE(LOWORD(v)) == 5 && HIBYTE(LOWORD(v))))) && rexsh_cc6();
    return r;
}
static int edit331(HWND h) { char c[12]; return h && GetClassNameA(h, c, sizeof c) == 4 && !lstrcmpiA(c, "Edit"); }

static HBRUSH shift331(HWND par, HWND ctl, HDC dc, HBRUSH b)
{
    LOGBRUSH lb; RECT r; POINT o; ED331 *e; HDC m, t; HBITMAP bm, tb; HGDIOBJ ob, ov, ot; int w, h, x, y, i, k; HBRUSH n;
    memset(&lb, 0, sizeof lb);
    if (!GetObjectA(b, sizeof lb, &lb) || (lb.lbStyle != BS_PATTERN && lb.lbStyle != BS_DIBPATTERN && lb.lbStyle != BS_DIBPATTERNPT)) return b;
    GetClientRect(ctl, &r); w = r.right; h = r.bottom; o.x = o.y = 0; MapWindowPoints(ctl, par, &o, 1);
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096 || (!o.x && !o.y)) return b;
    e = (ED331 *)GetPropA(ctl, P_BR);
    if (e && e->from == b && e->w == w && e->h == h && e->dx == o.x && e->dy == o.y) return e->made;
    m = CreateCompatibleDC(dc); t = CreateCompatibleDC(dc); bm = CreateCompatibleBitmap(dc, w, h); tb = CreateCompatibleBitmap(dc, w, h);
    if (!m || !t || !bm || !tb) { if (m) DeleteDC(m); if (t) DeleteDC(t); if (bm) DeleteObject(bm); if (tb) DeleteObject(tb); return b; }
    ob = SelectObject(m, bm); ot = SelectObject(t, tb); SetTextColor(t, GetTextColor(dc)); SetBkColor(t, GetBkColor(dc));
    UnrealizeObject(b); SetBrushOrgEx(t, 0, 0, NULL); ov = SelectObject(t, b); PatBlt(t, 0, 0, w, h, PATCOPY); SelectObject(t, ov);      /* the pattern once, from its corner (Windows 95 / 98 count a brush's origin modulo 8) */
    x = o.x % w; if (x < 0) x += w; y = o.y % h; if (y < 0) y += h;         /* the field's corner is this point of the new pattern */
    for (i = 0; i < 2; i++) for (k = 0; k < 2; k++) {
        int l = x - (i ? 0 : w), tp = y - (k ? 0 : h), l0 = l < 0 ? 0 : l, t0 = tp < 0 ? 0 : tp, r1 = l + w > w ? w : l + w, b1 = tp + h > h ? h : tp + h;
        if (r1 <= l0 || b1 <= t0) continue;
        BitBlt(m, l0, t0, r1 - l0, b1 - t0, t, l0 - l, t0 - tp, SRCCOPY);
    }
    SelectObject(m, ob); DeleteDC(m); SelectObject(t, ot); DeleteDC(t); DeleteObject(tb);
    n = CreatePatternBrush(bm); DeleteObject(bm);
    if (!n) return b;
    if (!e) {
        e = (ED331 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof *e);
        if (!e || !SetPropA(ctl, P_BR, (HANDLE)e)) { if (e) HeapFree(GetProcessHeap(), 0, e); DeleteObject(n); return b; }
    } else if (e->made) DeleteObject(e->made);
    e->from = b; e->made = n; e->w = w; e->h = h; e->dx = o.x; e->dy = o.y;
    return n;
}
static BOOL CALLBACK drop331(HWND c, LPARAM l)                    /* the parent goes: what was made for its fields too */
{ ED331 *e = (ED331 *)RemovePropA(c, P_BR); (void)l; if (e) { if (e->made) DeleteObject(e->made); HeapFree(GetProcessHeap(), 0, e); } return TRUE; }

static LRESULT CALLBACK par331(HWND h, UINT m, WPARAM w, LPARAM l)
{
    WNDPROC old = (WNDPROC)GetPropA(h, P_OLD); LRESULT r; int wide = IsWindowUnicode(h);
    if (!old) return wide ? DefWindowProcW(h, m, w, l) : DefWindowProcA(h, m, w, l);
    if (m == WM_DESTROY) EnumChildWindows(h, drop331, 0);
    if (m == WM_NCDESTROY) {
        if ((WNDPROC)GetWindowLongPtrA(h, GWLP_WNDPROC) == par331 || (WNDPROC)GetWindowLongPtrW(h, GWLP_WNDPROC) == par331) { if (wide) SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)old); else SetWindowLongPtrA(h, GWLP_WNDPROC, (LONG_PTR)old); RemovePropA(h, P_OLD); }
        return wide ? CallWindowProcW(old, h, m, w, l) : CallWindowProcA(old, h, m, w, l);
    }
    r = wide ? CallWindowProcW(old, h, m, w, l) : CallWindowProcA(old, h, m, w, l);
    if (r && (m == WM_CTLCOLOREDIT || m == WM_CTLCOLORSTATIC) && edit331((HWND)l) && GetParent((HWND)l) == h) r = (LRESULT)shift331(h, (HWND)l, (HDC)w, (HBRUSH)r);
    return r;
}
int rexsh_eb331;                                                 /* such a brush has been made, and the thunks are there to see the questions */
void rexsh_ask331(HWND h, UINT m, HWND ctl)                      /* a window is asked for the colours of a control */
{
    if ((m == WM_CTLCOLOREDIT || m == WM_CTLCOLORSTATIC) && edit331(ctl) && GetParent(ctl) == h && !GetPropA(h, P_OLD) && GetWindowThreadProcessId(h, NULL) == GetCurrentThreadId()) {
        int wide = IsWindowUnicode(h); LONG_PTR p = wide ? GetWindowLongPtrW(h, GWLP_WNDPROC) : GetWindowLongPtrA(h, GWLP_WNDPROC);
        if (p && SetPropA(h, P_OLD, (HANDLE)p)) {
            if (wide) SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)par331); else SetWindowLongPtrA(h, GWLP_WNDPROC, (LONG_PTR)par331);
            InvalidateRect(ctl, NULL, TRUE);                     /* (this answer may still go by the old way) */
        }
    }
}
static LRESULT CALLBACK hook331(int code, WPARAM w, LPARAM l)
{
    const CWPSTRUCT *c = (const CWPSTRUCT *)l;
    if (code == HC_ACTION && c) rexsh_ask331(c->hwnd, c->message, (HWND)c->lParam);
    return CallNextHookEx(NULL, code, w, l);
}
/* a program has made a brush of this bitmap (rex_CreatePatternBrush) */
void rexsh_editbrush(HBITMAP bm)
{
    static DWORD tid[16]; static LONG n; BITMAP b; DWORD t; int i;
    if (!on331() || !GetObjectA(bm, sizeof b, &b) || (b.bmWidth <= 8 && b.bmHeight <= 8)) return;
    { DWORD v = GetVersion(); if (!(v & 0x80000000UL) && LOBYTE(LOWORD(v)) <= 4) { rexsh_eb331 = 1; return; } }
    t = GetCurrentThreadId();
    for (i = 0; i < 16; i++) if (tid[i] == t) return;
    i = (int)rexl_add(&n, 1) - 1; if (i >= 16) return;
    tid[i] = t;
    if (SetWindowsHookExA(WH_CALLWNDPROC, hook331, NULL, t)) rexsh_trace("edit fields: a program for common controls 6 paints them with a pattern", NULL, (DWORD)b.bmWidth, (DWORD)b.bmHeight);
}
