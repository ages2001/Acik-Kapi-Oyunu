/*
 * shimapi331.c - RetroExtender shim, batch 331: where the pattern of an edit field begins
 * by the Retro Driver Consortium (initial development: ages2001)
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
LRESULT WINAPI rex_CallWindowProcA(WNDPROC, HWND, UINT, WPARAM, LPARAM); LRESULT WINAPI rex_CallWindowProcW(WNDPROC, HWND, UINT, WPARAM, LPARAM);      /* shimapi80.c: a DC goes with the message on NT 3.x */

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

/* Windows 95 has no brushes with a pattern larger than 8 x 8 points (its documentation says so; the fields of CrystalDiskInfo were
 * grey there).  A program gets a brush in the pattern's most frequent colour, and the pattern is kept: a field that cannot be typed
 * into is painted with it when it asks for its colours, and takes no brush for itself. */
static struct { HBRUSH b; HBITMAP bm; int w, h; } g_p95[32]; static int g_np95;
BOOL WINAPI rex_BitBlt(HDC dc, int x, int y, int w, int h, HDC src, int sx, int sy, DWORD rop);       /* shimapi17.c, shimapi333.c: true colours to 16 */
static int is95(void) { DWORD v = GetVersion(); return (v & 0x80000000UL) && LOWORD(v) == 4; }
HBRUSH rexsh_brush95(HBITMAP bm)
{
    BITMAP o; HDC s, a, d; HBITMAP n; HGDIOBJ oa, od; COLORREF c[24], best = 0; int k[24], u = 0, i, x, y, m = 0, at; HBRUSH b;
    if (!is95() || !bm || !GetObjectA(bm, sizeof o, &o) || (o.bmWidth <= 8 && o.bmHeight <= 8) || o.bmWidth > 4096 || o.bmHeight > 4096) return NULL;
    s = GetDC(NULL); if (!s) return NULL;
    a = CreateCompatibleDC(s); d = CreateCompatibleDC(s); n = CreateCompatibleBitmap(s, o.bmWidth, o.bmHeight); ReleaseDC(NULL, s);
    oa = a ? SelectObject(a, bm) : NULL; od = d && n ? SelectObject(d, n) : NULL;
    if (oa && od && rex_BitBlt(d, 0, 0, o.bmWidth, o.bmHeight, a, 0, 0, SRCCOPY)) {
        for (y = 0; y < 16; y++) for (x = 0; x < 32; x++) {
            COLORREF q = GetPixel(d, (x * 2 + 1) * o.bmWidth / 64, (y * 2 + 1) * o.bmHeight / 32);
            for (i = 0; i < u && c[i] != q; i++) ;
            if (i == u) { if (u == 24) continue; c[u] = q; k[u++] = 0; }
            if (++k[i] > m) { m = k[i]; best = q; }
        }
    } else m = 0;
    b = NULL;
    if (m) {      /* 8 x 8 points of it: Windows 95 gives two solid brushes of one colour one number (seen: the title had a field's frame) */
        HBITMAP t = CreateCompatibleBitmap(d, 8, 8); HGDIOBJ ot = t ? SelectObject(a, t) : NULL; HBRUSH f = CreateSolidBrush(best); RECT r;
        SetRect(&r, 0, 0, 8, 8); if (ot && f) { FillRect(a, &r, f); SelectObject(a, oa); b = CreatePatternBrush(t); }
        if (f) DeleteObject(f); if (t) DeleteObject(t);
    }
    if (oa) SelectObject(a, oa); if (od) SelectObject(d, od); if (a) DeleteDC(a); if (d) DeleteDC(d);
    if (!b) { if (n) DeleteObject(n); return NULL; }
    for (at = 0; at < g_np95 && g_p95[at].b != b; at++) ;                            /* (a number that comes again) */
    if (at == g_np95) { if (g_np95 < 32) g_np95++; else { static int turn; at = turn++ & 31; } }
    if (g_p95[at].bm) DeleteObject(g_p95[at].bm);
    g_p95[at].bm = n; g_p95[at].w = o.bmWidth; g_p95[at].h = o.bmHeight; g_p95[at].b = b;
    return b;
}
static HBRUSH ground95(HWND ctl, HDC dc, HBRUSH b)
{
    LOGBRUSH l; RECT r; HDC m; HGDIOBJ o; int i, x, y; LONG st = GetWindowLongA(ctl, GWL_STYLE);
    for (i = 0; i < g_np95 && g_p95[i].b != b; i++) ;
    if (i == g_np95 || !(st & ES_READONLY) || (st & ES_MULTILINE) || !GetObjectA(b, sizeof l, &l) || l.lbStyle != BS_PATTERN) return b;
    GetClientRect(ctl, &r); m = CreateCompatibleDC(dc); if (!m) return b;
    o = SelectObject(m, g_p95[i].bm); if (!o) { DeleteDC(m); return b; }
    for (y = 0; y < r.bottom; y += g_p95[i].h) for (x = 0; x < r.right; x += g_p95[i].w) BitBlt(dc, x, y, g_p95[i].w, g_p95[i].h, m, 0, 0, SRCCOPY);
    SelectObject(m, o); DeleteDC(m); SetBkMode(dc, TRANSPARENT);
    return (HBRUSH)GetStockObject(HOLLOW_BRUSH);
}
static HBRUSH shift331(HWND par, HWND ctl, HDC dc, HBRUSH b)
{
    LOGBRUSH lb; RECT r; POINT o; ED331 *e; HDC m, t; HBITMAP bm, tb; HGDIOBJ ob, ov, ot; int w, h, x, y, i, k; HBRUSH n;
    if (is95()) return ground95(ctl, dc, b);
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
        return wide ? rex_CallWindowProcW(old, h, m, w, l) : rex_CallWindowProcA(old, h, m, w, l);
    }
    r = wide ? rex_CallWindowProcW(old, h, m, w, l) : rex_CallWindowProcA(old, h, m, w, l);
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
