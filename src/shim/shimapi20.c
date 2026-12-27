/*
 * shimapi20.c - RetroExtender missing-API implementations, batch 20
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The classic look of Windows controls, drawn with plain GDI, for hosts
 * whose USER32 has no DrawEdge / DrawFrameControl (NT 3.1; NT 3.5 before SP3):
 * edges with their four colour rings, push buttons, check boxes, radio
 * buttons, caption buttons (close, minimise, maximise, restore, help),
 * scroll arrows, the size grip and the menu glyphs.
 *
 * Programs that paint their own "native" widgets call these two functions
 * for every button they show (Firefox's classic theme, Qt's windows style,
 * MFC, wxWidgets, comctl32 6), so what they draw has to be what Windows 95 /
 * NT 4.0 draw, pixel for pixel at the usual sizes: src/test/uitest.c paints
 * the same list of controls once through the host's USER32 and once through
 * the code below and counts the pixels that differ.
 *
 * Windows takes the glyphs from the Marlett font; these hosts do not have
 * it, so each glyph is drawn as a simple figure (two strokes, a bar, a box,
 * a triangle ...) with the position and size it has on NT 4.0 at that
 * control size (shimui20.h, measured by tools/mkuitab.py).
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

DWORD WINAPI rex_GetSysColor(int i);                                 /* shimapi19.c */

#ifndef COLOR_3DDKSHADOW
#define COLOR_3DDKSHADOW 21
#define COLOR_3DLIGHT    22
#endif
#ifndef COLOR_BTNHIGHLIGHT
#define COLOR_BTNHIGHLIGHT 20
#endif

/* edge / frame-control constants (the NT 3.1 SDK headers have none) */
#define E_RO 0x0001
#define E_SO 0x0002
#define E_RI 0x0004
#define E_SI 0x0008
#define F_LEFT 0x0001
#define F_TOP 0x0002
#define F_RIGHT 0x0004
#define F_BOTTOM 0x0008
#define F_RECT 0x000F
#define F_DIAGONAL 0x0010
#define F_MIDDLE 0x0800
#define F_SOFT 0x1000
#define F_ADJUST 0x2000
#define F_FLAT 0x4000
#define F_MONO 0x8000
#define S_INACTIVE 0x0100
#define S_PUSHED 0x0200
#define S_CHECKED 0x0400
#define S_ADJUST 0x2000
#define S_FLAT 0x4000
#define S_MONO 0x8000

#define NONE (-1)

/* ---- primitives ---------------------------------------------------------- */
/* an area in a system colour (dithered where the system would dither) */
static void area20(HDC dc, int l, int t, int r, int b, COLORREF c)
{
    RECT rc; HBRUSH br;
    if (r <= l || b <= t) return;
    br = CreateSolidBrush(c);
    if (!br) return;
    rc.left = l; rc.top = t; rc.right = r; rc.bottom = b;
    FillRect(dc, &rc, br);
    DeleteObject(br);
}
/* lines and glyph pixels: the nearest pure colour, as a pen gives */
static void bar20(HDC dc, int l, int t, int r, int b, COLORREF c)
{
    RECT rc; COLORREF o;
    if (r <= l || b <= t) return;
    rc.left = l; rc.top = t; rc.right = r; rc.bottom = b;
    o = SetBkColor(dc, GetNearestColor(dc, c));
    ExtTextOutA(dc, 0, 0, ETO_OPAQUE, &rc, NULL, 0, NULL);
    SetBkColor(dc, o);
}
#define SC(i) ((COLORREF)rex_GetSysColor(i))

/* ---- DrawEdge ------------------------------------------------------------ */
/* colour of each ring, by the four BDR_ bits (raised outer 1, sunken outer 2,
 * raised inner 4, sunken inner 8) */
static const signed char lt_in[16] = {
    NONE, NONE, NONE, NONE, NONE, COLOR_BTNHIGHLIGHT, COLOR_BTNHIGHLIGHT, NONE,
    NONE, COLOR_3DDKSHADOW, COLOR_3DDKSHADOW, NONE, NONE, NONE, NONE, NONE };
static const signed char lt_out[16] = {
    NONE, COLOR_3DLIGHT, COLOR_BTNSHADOW, NONE, COLOR_BTNHIGHLIGHT, COLOR_3DLIGHT, COLOR_BTNSHADOW, NONE,
    COLOR_3DDKSHADOW, COLOR_3DLIGHT, COLOR_BTNSHADOW, NONE, NONE, COLOR_3DLIGHT, COLOR_BTNSHADOW, NONE };
static const signed char rb_in[16] = {
    NONE, NONE, NONE, NONE, NONE, COLOR_BTNSHADOW, COLOR_BTNSHADOW, NONE,
    NONE, COLOR_3DLIGHT, COLOR_3DLIGHT, NONE, NONE, NONE, NONE, NONE };
static const signed char rb_out[16] = {
    NONE, COLOR_3DDKSHADOW, COLOR_BTNHIGHLIGHT, NONE, COLOR_BTNSHADOW, COLOR_3DDKSHADOW, COLOR_BTNHIGHLIGHT, NONE,
    COLOR_3DLIGHT, COLOR_3DDKSHADOW, COLOR_BTNHIGHLIGHT, NONE, NONE, COLOR_3DDKSHADOW, COLOR_BTNHIGHLIGHT, NONE };
static const signed char lt_in_soft[16] = {
    NONE, NONE, NONE, NONE, NONE, COLOR_3DLIGHT, COLOR_3DLIGHT, NONE,
    NONE, COLOR_BTNSHADOW, COLOR_BTNSHADOW, NONE, NONE, NONE, NONE, NONE };
static const signed char lt_out_soft[16] = {
    NONE, COLOR_BTNHIGHLIGHT, COLOR_3DDKSHADOW, NONE, COLOR_3DLIGHT, COLOR_BTNHIGHLIGHT, COLOR_3DDKSHADOW, NONE,
    COLOR_BTNSHADOW, COLOR_BTNHIGHLIGHT, COLOR_3DDKSHADOW, NONE, NONE, COLOR_BTNHIGHLIGHT, COLOR_3DDKSHADOW, NONE };
static const signed char in_mono[16] = {
    NONE, NONE, NONE, NONE, NONE, COLOR_WINDOW, COLOR_WINDOW, COLOR_WINDOW,
    NONE, COLOR_WINDOW, COLOR_WINDOW, COLOR_WINDOW, NONE, COLOR_WINDOW, COLOR_WINDOW, COLOR_WINDOW };
static const signed char out_mono[16] = {
    NONE, COLOR_WINDOWFRAME, COLOR_WINDOWFRAME, COLOR_WINDOWFRAME, COLOR_WINDOW, COLOR_WINDOWFRAME, COLOR_WINDOWFRAME, COLOR_WINDOWFRAME,
    COLOR_WINDOW, COLOR_WINDOWFRAME, COLOR_WINDOWFRAME, COLOR_WINDOWFRAME, COLOR_WINDOW, COLOR_WINDOWFRAME, COLOR_WINDOWFRAME, COLOR_WINDOWFRAME };
static const signed char in_flat[16] = {
    NONE, NONE, NONE, NONE, NONE, COLOR_BTNFACE, COLOR_BTNFACE, COLOR_BTNFACE,
    NONE, COLOR_BTNFACE, COLOR_BTNFACE, COLOR_BTNFACE, NONE, COLOR_BTNFACE, COLOR_BTNFACE, COLOR_BTNFACE };
static const signed char out_flat[16] = {
    NONE, COLOR_BTNSHADOW, COLOR_BTNSHADOW, COLOR_BTNSHADOW, COLOR_BTNFACE, COLOR_BTNSHADOW, COLOR_BTNSHADOW, COLOR_BTNSHADOW,
    COLOR_BTNFACE, COLOR_BTNSHADOW, COLOR_BTNSHADOW, COLOR_BTNSHADOW, COLOR_BTNFACE, COLOR_BTNSHADOW, COLOR_BTNSHADOW, COLOR_BTNSHADOW };

/* one pixel line from (x0, y0), n pixels along (dx, dy) */
static void run20(HDC dc, int x0, int y0, int n, int dx, int dy, int ci)
{
    if (ci == NONE || n <= 0) return;
    if (dx && !dy) bar20(dc, x0, y0, x0 + n, y0 + 1, SC(ci));
    else if (dy && !dx) bar20(dc, x0, y0, x0 + 1, y0 + n, SC(ci));
    else { int i; COLORREF c = SC(ci); for (i = 0; i < n; i++) bar20(dc, x0 + i * dx, y0 + i * dy, x0 + i * dx + 1, y0 + i * dy + 1, c); }
}

/* A diagonal edge.  Where its two lines run, and which side of them is the
 * inside, follows no simple rule in Windows; the cases here are the ones
 * Bertho Stultiens measured on Windows 95 for Wine (dlls/user32/uitools.c,
 * LGPL 2.1 or later).  Drawn with pens, whose lines leave out their last point. */
static HPEN pen20(int ci) { return ci == NONE ? NULL : CreatePen(PS_SOLID, 0, SC(ci)); }
static void line20(HDC dc, HPEN p, int x0, int y0, int x1, int y1)
{
    HGDIOBJ o; if (!p) return;
    o = SelectObject(dc, p); MoveToEx(dc, x0, y0, NULL); LineTo(dc, x1, y1); SelectObject(dc, o);
}
static BOOL diag20(HDC dc, LPRECT rc, UINT edge, UINT fl)
{
    int i = edge & 15, w = rc->right - rc->left, h = rc->bottom - rc->top, n = w < h ? w : h, oc, ic, sx, sy, ex, ey, k;
    int add = (in_mono[i] != NONE ? 1 : 0) + (out_mono[i] != NONE ? 1 : 0), l = rc->left, t = rc->top, r = rc->right, b = rc->bottom;
    BOOL ok = !(((i & 12) == 12 || (i & 3) == 3) && !(fl & (F_FLAT | F_MONO))); POINT p[4], was; HPEN po, pi;
    if (fl & F_MONO) { oc = out_mono[i]; ic = in_mono[i]; }
    else if (fl & F_FLAT) { oc = out_flat[i]; ic = in_flat[i]; }
    else if (fl & F_BOTTOM) { oc = rb_out[i]; ic = rb_in[i]; }                       /* (soft or not) */
    else if (fl & F_SOFT) { oc = lt_out_soft[i]; ic = lt_in_soft[i]; }
    else { oc = lt_out[i]; ic = lt_in[i]; }
    po = pen20(oc); pi = pen20(ic);
    MoveToEx(dc, 0, 0, &was);
    k = (int)(fl & F_RECT);
    switch (k) {
    case 0: case F_LEFT: case F_BOTTOM: case F_BOTTOM | F_LEFT:                      /* ends at the left, below */
        ex = l - 1; sx = ex + n; ey = b; sy = ey - n; break;
    case F_TOP | F_LEFT: case F_BOTTOM | F_RIGHT:                                    /* at the left, above */
        ex = l - 1; sx = ex + n; ey = t - 1; sy = ey + n; break;
    default:                                                                         /* at the right, above */
        sx = l; ex = sx + n; sy = b - 1; ey = sy - n; break;
    }
    line20(dc, po, sx, sy, ex, ey);
    switch (k) {
    case 0: case F_LEFT: case F_BOTTOM: case F_BOTTOM | F_LEFT:
        line20(dc, pi, sx - 1, sy, ex, ey - 1);
        p[0].x = sx - add; p[0].y = sy; p[1].x = l; p[1].y = t; p[2].x = ex + 1; p[2].y = ey - 1 - add; p[3] = p[2]; break;
    case F_BOTTOM | F_RIGHT:
        line20(dc, pi, sx - 1, sy, ex, ey + 1);
        p[0].x = sx - add; p[0].y = sy; p[1].x = l; p[1].y = b - 1; p[2].x = ex + 1; p[2].y = ey + 1 + add; p[3] = p[2]; break;
    case F_BOTTOM | F_RIGHT | F_TOP: case F_RECT: case F_TOP | F_RIGHT: case F_RIGHT | F_TOP | F_LEFT:
        line20(dc, pi, sx + 1, sy, ex, ey + 1);
        p[0].x = ex - 1; p[0].y = ey + 1 + add; p[1].x = r - 1; p[1].y = t + add; p[2].x = r - 1; p[2].y = b - 1; p[3].x = sx + add; p[3].y = sy; break;
    case F_TOP | F_LEFT:
        line20(dc, pi, sx, sy - 1, ex + 1, ey);
        p[0].x = ex + 1 + add; p[0].y = ey + 1; p[1].x = r - 1; p[1].y = t; p[2].x = r - 1; p[2].y = b - 1 - add; p[3].x = sx; p[3].y = sy - add; break;
    case F_TOP: case F_BOTTOM | F_TOP: case F_BOTTOM | F_TOP | F_LEFT:
        line20(dc, pi, sx + 1, sy - 1, ex, ey);
        p[0].x = ex - 1; p[0].y = ey + 1; p[1].x = r - 1; p[1].y = t; p[2].x = r - 1; p[2].y = b - 1 - add; p[3].x = sx + add; p[3].y = sy - add; break;
    default:                                                                         /* right; right and left; right, left and bottom */
        line20(dc, pi, sx, sy, ex - 1, ey + 1);
        p[0].x = sx; p[0].y = sy; p[1].x = l; p[1].y = t + add; p[2].x = ex - 1 - add; p[2].y = ey + 1 + add; p[3] = p[2]; break;
    }
    if ((fl & F_MIDDLE) && ok) {
        int c = fl & F_MONO ? COLOR_WINDOW : COLOR_BTNFACE; HPEN pm = pen20(c); HBRUSH bm = CreateSolidBrush(SC(c)); HGDIOBJ o1 = SelectObject(dc, pm), o2 = SelectObject(dc, bm);
        Polygon(dc, p, 4);
        SelectObject(dc, o1); SelectObject(dc, o2); DeleteObject(pm); DeleteObject(bm);
    }
    if (fl & F_ADJUST) {
        if (fl & F_LEFT) rc->left += add;
        if (fl & F_RIGHT) rc->right -= add;
        if (fl & F_TOP) rc->top += add;
        if (fl & F_BOTTOM) rc->bottom -= add;
    }
    if (po) DeleteObject(po);
    if (pi) DeleteObject(pi);
    MoveToEx(dc, was.x, was.y, NULL);
    return ok;
}

BOOL rexui_DrawEdge(HDC dc, LPRECT rc, UINT edge, UINT fl)
{
    int i = edge & 15, lti, lto, rbi, rbo, l, t, r, b, lb = 0, rt = 0, rbp = 0, ltp = 0, add;
    BOOL any;
    if (!rc) return FALSE;
    if (fl & F_DIAGONAL) return diag20(dc, rc, edge, fl);
    if (fl & F_MONO) { lti = rbi = in_mono[i]; lto = rbo = out_mono[i]; }
    else if (fl & F_FLAT) { lti = rbi = in_flat[i]; lto = rbo = out_flat[i]; }
    else if (fl & F_SOFT) { lti = lt_in_soft[i]; lto = lt_out_soft[i]; rbi = rb_in[i]; rbo = rb_out[i]; }
    else { lti = lt_in[i]; lto = lt_out[i]; rbi = rb_in[i]; rbo = rb_out[i]; }
    any = !(((i & 12) == 12 || (i & 3) == 3) && !(fl & (F_FLAT | F_MONO)));       /* (no edge at all: the middle is filled, TRUE) */
    l = rc->left; t = rc->top; r = rc->right; b = rc->bottom;
    if ((fl & (F_BOTTOM | F_LEFT)) == (F_BOTTOM | F_LEFT)) lb = 1;
    if ((fl & (F_TOP | F_RIGHT)) == (F_TOP | F_RIGHT)) rt = 1;
    if ((fl & (F_BOTTOM | F_RIGHT)) == (F_BOTTOM | F_RIGHT)) rbp = 1;
    if ((fl & (F_TOP | F_LEFT)) == (F_TOP | F_LEFT)) ltp = 1;
    /* the interior first: the rings go over its border */
    add = (in_mono[i] != NONE ? 1 : 0) + (out_mono[i] != NONE ? 1 : 0);
    if ((fl & F_MIDDLE) && any) {
        int il = l + ((fl & F_LEFT) ? add : 0), it = t + ((fl & F_TOP) ? add : 0);
        int ir = r - ((fl & F_RIGHT) ? add : 0), ib = b - ((fl & F_BOTTOM) ? add : 0);
        area20(dc, il, it, ir, ib, SC((fl & F_MONO) ? COLOR_WINDOW : COLOR_BTNFACE));
    }
    /* outer ring: the bottom and right lines own the corners they touch */
    if (fl & F_TOP)    run20(dc, l, t, r - l, 1, 0, lto);
    if (fl & F_LEFT)   run20(dc, l, t, b - t, 0, 1, lto);
    if (fl & F_BOTTOM) run20(dc, l, b - 1, r - l, 1, 0, rbo);
    if (fl & F_RIGHT)  run20(dc, r - 1, t, b - t, 0, 1, rbo);
    /* inner ring */
    if (fl & F_TOP)    run20(dc, l + ltp, t + 1, (r - rt) - (l + ltp), 1, 0, lti);
    if (fl & F_LEFT)   run20(dc, l + 1, t + ltp, (b - lb) - (t + ltp), 0, 1, lti);
    if (fl & F_BOTTOM) run20(dc, l + lb, b - 2, (r - rbp) - (l + lb), 1, 0, rbi);
    if (fl & F_RIGHT)  run20(dc, r - 2, t + rt, (b - rbp) - (t + rt), 0, 1, rbi);
    if (fl & F_ADJUST) {
        if (fl & F_LEFT) rc->left += add;
        if (fl & F_RIGHT) rc->right -= add;
        if (fl & F_TOP) rc->top += add;
        if (fl & F_BOTTOM) rc->bottom -= add;
    }
    return any;
}

/* ---- glyphs -------------------------------------------------------------- */
/* Windows takes them from the Marlett font, scaled to the control and hinted;
 * shimui20.h has, per size of the control's square, where each one came out
 * on NT 4.0 and how big (tools/mkuitab.py).  Sizes the table does not have -
 * or that did not come out as a plain figure - are drawn from proportions. */
#include "shimui20.h"

typedef struct { HDC dc; int ox, oy, s; COLORREF c; } G20;       /* the square's origin and side */
static void gbar(const G20 *g, int l, int t, int r, int b)
{ bar20(g->dc, g->ox + l, g->oy + t, g->ox + r, g->oy + b, g->c); }
static const signed char *row20(const signed char *tab, int cols, int lo, int hi, int s)
{
    const signed char *r; int i;
    if (s < lo || s > hi) return NULL;
    r = tab + (s - lo) * cols;
    for (i = 0; i < cols; i++) if (r[i]) return r;
    return NULL;
}
#define ROW(tab, s) row20(&tab[0][0], (int)sizeof tab[0], UI20_LO, UI20_HI, s)
#define MROW(tab, s) row20(&tab[0][0], (int)sizeof tab[0], UI20_MLO, UI20_MHI, s)

static void cross20(const G20 *g, int x, int y, int w, int h, int th, int off)
{
    int i;
    for (i = 0; i < h; i++) {
        int a = i + off, b = i + off + th;
        if (a < 0) a = 0;
        if (b > w) b = w;
        gbar(g, x + a, y + i, x + b, y + i + 1);
        gbar(g, x + w - b, y + i, x + w - a, y + i + 1);
    }
}
static void box20(const G20 *g, int x, int y, int w, int h, int tt, int ts)
{
    gbar(g, x, y, x + w, y + tt);                 /* the title bar */
    gbar(g, x, y, x + ts, y + h);
    gbar(g, x + w - ts, y, x + w, y + h);
    gbar(g, x, y + h - ts, x + w, y + h);
}
static void g_close(const G20 *g)
{
    const signed char *r = ROW(ui20_close, g->s);
    if (r) cross20(g, r[0], r[1], r[2], r[3], r[4], r[5]);
    else {
        int in = g->s - 4, n = (in * 5 / 8) | 1, th = in >= 21 ? 5 : in >= 11 ? 3 : 1;
        if (n < 3) n = 3;
        cross20(g, 2 + (in - n) / 2, 2 + (in - n) / 2, n, n, th, -(th / 2));
    }
}
static void g_min(const G20 *g)
{
    const signed char *r = ROW(ui20_min, g->s);
    if (r) gbar(g, r[0], r[1], r[0] + r[2], r[1] + r[3]);
    else { int in = g->s - 4, th = in >= 20 ? 3 : in >= 6 ? 2 : 1; gbar(g, 2 + in / 8, 2 + in - in / 5 - th, 2 + in / 8 + in / 2, 2 + in - in / 5); }
}
static void g_max(const G20 *g)
{
    const signed char *r = ROW(ui20_max, g->s);
    if (r) box20(g, r[0], r[1], r[2], r[3], r[4], r[5]);
    else { int in = g->s - 4, w = in * 3 / 4, ts = in >= 24 ? 2 : 1; box20(g, 2 + (in - w) / 2, 2 + (in - w) / 2, w, w, ts + 1, ts); }
}
/* a bar minus the rectangle (fl, ft, fr, fb), which lies at its bottom left */
static void gbar_out(const G20 *g, int l, int t, int r, int b, int fl, int ft, int fr, int fb)
{
    (void)fl; (void)fb;
    if (t < ft) gbar(g, l, t, r, b < ft ? b : ft);                    /* the part above it */
    if (r > fr && b > ft) gbar(g, l > fr ? l : fr, t > ft ? t : ft, r, b);   /* the part right of it */
}
/* two windows, the front one (f) hiding what it covers of the back one (b) */
static void two20(const G20 *g, int bx, int by, int bw, int bh, int fx, int fy, int fw, int fh, int tt, int ts)
{
    int fr = fx + fw, fb = fy + fh;
    gbar_out(g, bx, by, bx + bw, by + tt, fx, fy, fr, fb);
    gbar_out(g, bx, by, bx + ts, by + bh, fx, fy, fr, fb);
    gbar_out(g, bx + bw - ts, by, bx + bw, by + bh, fx, fy, fr, fb);
    gbar_out(g, bx, by + bh - ts, bx + bw, by + bh, fx, fy, fr, fb);
    box20(g, fx, fy, fw, fh, tt, ts);
}
static void g_restore(const G20 *g)
{
    const signed char *r = ROW(ui20_restore, g->s);
    if (r) two20(g, r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8], r[9]);
    else {
        int in = g->s - 4, w = in * 5 / 9, d = in / 5, ts = in >= 24 ? 2 : 1, x = 2 + (in - w - d) / 2, y = 2 + (in - w - d) / 2;
        if (w < 3) w = 3;
        if (d < 1) d = 1;
        two20(g, x + d, y, w, w, x, y + d, w, w, ts + 1, ts);
    }
}
static void g_help(const G20 *g)
{
    /* a question mark, 6 x 9 units in the middle */
    int in = g->s - 4, u = in >= 20 ? 2 : 1, x = 2 + (in - 6 * u) / 2, y = 2 + (in - 9 * u) / 2;
    gbar(g, x + 1 * u, y, x + 5 * u, y + 1 * u);
    gbar(g, x, y + 1 * u, x + 2 * u, y + 3 * u);
    gbar(g, x + 4 * u, y + 1 * u, x + 6 * u, y + 3 * u);
    gbar(g, x + 3 * u, y + 3 * u, x + 5 * u, y + 4 * u);
    gbar(g, x + 2 * u, y + 4 * u, x + 4 * u, y + 6 * u);
    gbar(g, x + 2 * u, y + 7 * u, x + 4 * u, y + 9 * u);
}
/* a triangle of n rows whose apex is at (ax, ay); dir 0 up, 1 down, 2 left, 3 right */
static void tri20(HDC dc, int ax, int ay, int n, int dir, COLORREF c)
{
    int i;
    for (i = 0; i < n; i++) {
        if (dir == 0) bar20(dc, ax - i, ay + i, ax + i + 1, ay + i + 1, c);
        else if (dir == 1) bar20(dc, ax - i, ay - i, ax + i + 1, ay - i + 1, c);
        else if (dir == 2) bar20(dc, ax + i, ay - i, ax + i + 1, ay + i + 1, c);
        else bar20(dc, ax - i, ay - i, ax - i + 1, ay + i + 1, c);
    }
}
/* the check mark: a short leg down to the vertex column v, a long leg of nl
 * columns up from it, every column th pixels tall; (x, y) = its box's corner */
static void check20(HDC dc, int x, int y, int v, int nl, int th, COLORREF c)
{
    int j;
    for (j = 0; j < v + 1 + nl; j++) {
        int top = j <= v ? nl - (v - j) : nl - (j - v);
        bar20(dc, x + j, y + top, x + j + 1, y + top + th, c);
    }
}

/* the square in the middle of a rectangle (side = the shorter dimension) */
static int square20(const RECT *r, RECT *o)
{
    int w = r->right - r->left, h = r->bottom - r->top;
    *o = *r;
    if (w > h) { o->left += (w - h) / 2; o->right = o->left + h; return h; }
    if (h > w) { o->top += (h - w) / 2; o->bottom = o->top + w; return w; }
    return w;
}

/* the 50 % pattern of a "checked" (held down) button */
static void dither20(HDC dc, const RECT *r)
{
    static const WORD bits[8] = { 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA };
    if (SC(COLOR_BTNHIGHLIGHT) == RGB(255, 255, 255)) {
        HBITMAP bm = CreateBitmap(8, 8, 1, 1, bits); HBRUSH br = bm ? CreatePatternBrush(bm) : NULL;
        area20(dc, r->left, r->top, r->right, r->bottom, SC(COLOR_BTNFACE));
        if (br) {
            COLORREF ob = SetBkColor(dc, RGB(255, 255, 255)), ot = SetTextColor(dc, RGB(0, 0, 0));
            HGDIOBJ o = SelectObject(dc, br);
            PatBlt(dc, r->left, r->top, r->right - r->left, r->bottom - r->top, 0x00FA0089UL);   /* DPo */
            SelectObject(dc, o); SetBkColor(dc, ob); SetTextColor(dc, ot);
            DeleteObject(br);
        }
        if (bm) DeleteObject(bm);
    } else area20(dc, r->left, r->top, r->right, r->bottom, SC(COLOR_BTNHIGHLIGHT));
}

/* ---- DrawFrameControl ---------------------------------------------------- */
static BOOL push20(HDC dc, LPRECT rc, UINT st)
{
    RECT r = *rc; UINT edge = (st & (S_PUSHED | S_CHECKED)) ? (E_SO | E_SI) : (E_RO | E_RI);
    if (st & S_CHECKED) {
        if (st & S_MONO) rexui_DrawEdge(dc, &r, edge, F_MONO | F_RECT | F_ADJUST);
        else rexui_DrawEdge(dc, &r, edge, (st & S_FLAT) | F_RECT | F_SOFT | F_ADJUST);
        dither20(dc, &r);
    } else if (st & S_MONO) {
        rexui_DrawEdge(dc, &r, edge, F_MONO | F_RECT | F_ADJUST);
        area20(dc, r.left, r.top, r.right, r.bottom, SC(COLOR_BTNFACE));
    } else rexui_DrawEdge(dc, &r, edge, (st & S_FLAT) | F_MIDDLE | F_RECT | F_SOFT);
    if (st & S_ADJUST) { rc->left += 2; rc->top += 2; rc->right -= 2; rc->bottom -= 2; }
    return TRUE;
}

static BOOL checkbox20(HDC dc, LPRECT rc, UINT st)
{
    RECT q, r; int s = square20(rc, &q), u = s / 12, k;
    r = q;
    if (u < 1) u = 1;
    /* the frame scales with the box: every ring is s / 12 pixels thick */
    if (st & (S_FLAT | S_MONO)) {
        bar20(dc, r.left, r.top, r.right, r.bottom, SC(COLOR_WINDOWFRAME));
        r.left += 2 * u; r.top += 2 * u; r.right -= 2 * u; r.bottom -= 2 * u;
    } else {
        for (k = 0; k < 2; k++) {
            /* a ring u pixels thick; of the two corner blocks where the
             * colours meet, the dark one keeps all but the outermost line */
            COLORREF tl = SC(k ? COLOR_3DDKSHADOW : COLOR_BTNSHADOW), br = SC(k ? COLOR_3DLIGHT : COLOR_BTNHIGHLIGHT);
            bar20(dc, r.left, r.top, r.right, r.top + u, tl);
            bar20(dc, r.left, r.top, r.left + u, r.bottom, tl);
            bar20(dc, r.left + u, r.bottom - u, r.right, r.bottom, br);
            bar20(dc, r.left, r.bottom - 1, r.left + u, r.bottom, br);
            bar20(dc, r.right - u, r.top + u, r.right, r.bottom, br);
            bar20(dc, r.right - 1, r.top, r.right, r.top + u, br);
            r.left += u; r.top += u; r.right -= u; r.bottom -= u;
        }
    }
    if (st & (S_INACTIVE | S_PUSHED)) area20(dc, r.left, r.top, r.right, r.bottom, SC(COLOR_BTNFACE));
    else if ((st & 8 /* DFCS_BUTTON3STATE */) && (st & S_CHECKED)) dither20(dc, &r);
    else area20(dc, r.left, r.top, r.right, r.bottom, SC(COLOR_WINDOW));
    if (st & S_CHECKED) {
        const signed char *t = ROW(ui20_check, s);
        COLORREF c = SC((st & (S_INACTIVE | 8)) ? COLOR_BTNSHADOW : COLOR_WINDOWTEXT);
        if (t) check20(dc, q.left + t[0], q.top + t[1], t[2], t[3], t[4], c);
        else {
            int v = s / 6, nl = s / 4, th = s / 5;
            if (v < 1) v = 1;
            if (nl < 1) nl = 1;
            if (th < 2) th = 2;
            check20(dc, q.left + (s - (v + 1 + nl)) / 2 + 1, q.top + (s - (nl + th)) / 2 - 1, v, nl, th, c);
        }
    }
    return TRUE;
}

/* The radio button: a disc of diameter d with two one-pixel rings, the upper
 * left half of each darker than the lower right one, and a bullet.  Tested
 * per pixel against the circle; at d = 12 this is the classic picture. */
static BOOL radio20(HDC dc, LPRECT rc, UINT st)
{
    RECT q; int s = square20(rc, &q), kind = (st & 3) > 2 ? 2 : (int)(st & 3), x, y, d, ox, oy, bt;   /* 0 button, 1 image, 2 mask */
    COLORREF cs, cd, cl, ch, cw, cb;
    if (kind == 2 /* DFCS_BUTTONRADIOMASK */) {
        /* the mask: black where the button is, white around it */
        area20(dc, rc->left, rc->top, rc->right, rc->bottom, RGB(255, 255, 255));
        cs = cd = cl = ch = cw = cb = RGB(0, 0, 0);
        if ((st & S_CHECKED) && (st & S_INACTIVE)) cb = SC(COLOR_BTNSHADOW);
    } else {
        if (kind == 1 /* DFCS_BUTTONRADIOIMAGE */) area20(dc, rc->left, rc->top, rc->right, rc->bottom, RGB(0, 0, 0));
        cs = SC(COLOR_BTNSHADOW); cd = SC(COLOR_3DDKSHADOW); cl = SC(COLOR_3DLIGHT); ch = SC(COLOR_BTNHIGHLIGHT);
        cw = SC((st & (S_INACTIVE | S_PUSHED)) ? COLOR_BTNFACE : COLOR_WINDOW);
        cb = SC((st & S_INACTIVE) ? COLOR_BTNSHADOW : COLOR_WINDOWTEXT);
        if (st & (S_MONO | S_FLAT)) cs = ch = cd = cl = SC(COLOR_WINDOWFRAME);
    }
    d = s <= 12 ? s : 2 * ((s - 1) / 2);
    ox = q.left + (s - d + 1) / 2; oy = q.top + (s - d) / 2;
    bt = d <= 12 ? 16 : d <= 16 ? 40 : d <= 21 ? 50 : (2 * d - 25) * (2 * d - 25) / 4 - 5;   /* the bullet's radius, squared, in half pixels */
    for (y = 0; y < d; y++) {
        int x0 = 0; COLORREF c0 = 0; int have = 0;
        for (x = 0; x <= d; x++) {
            COLORREF c = 0; int in = 0;
            if (x < d) {
                long rr = (long)(2 * x - (d - 1)) * (2 * x - (d - 1)) + (long)(2 * y - (d - 1)) * (2 * y - (d - 1));
                int tl = x + y < d - 1, tie = x + y == d - 1;
                if (rr <= (long)d * d) {
                    in = 1;
                    if (rr > (long)(d - 2) * (d - 2)) c = (tl || tie) ? cs : ch;                 /* on the diagonal: dark */
                    else if (rr > (long)(d - 4) * (d - 4)) c = (tl || (tie && x > y)) ? cd : cl;
                    else if (rr <= bt && ((st & S_CHECKED) && (kind != 2 || (st & S_INACTIVE)))) c = cb;
                    else c = cw;
                }
            }
            if (have && (!in || c != c0)) { bar20(dc, ox + x0, oy + y, ox + x, oy + y + 1, c0); have = 0; }
            if (in && !have) { x0 = x; c0 = c; have = 1; }
        }
    }
    return TRUE;
}

/* a glyph on a button: black; pushed, one pixel down and right; inactive,
 * engraved (highlight under shadow) and never moved */
static void glyph20(HDC dc, const RECT *sq, int s, UINT st, void (*draw)(const G20 *))
{
    G20 g; g.dc = dc; g.ox = sq->left; g.oy = sq->top; g.s = s; g.c = SC(COLOR_BTNTEXT);
    if (st & S_INACTIVE) {
        G20 h = g; h.ox++; h.oy++; h.c = SC(COLOR_BTNHIGHLIGHT);
        draw(&h);
        g.c = SC(COLOR_BTNSHADOW);
    } else if (st & S_PUSHED) { g.ox++; g.oy++; }
    draw(&g);
}
/* the button under a caption or scroll glyph */
static void face20(HDC dc, const RECT *rc, UINT st, int scroll)
{
    RECT r = *rc;
    UINT edge = (st & S_PUSHED) ? (E_SO | E_SI) : (E_RO | E_RI);
    if (st & S_MONO) {
        rexui_DrawEdge(dc, &r, edge, F_RECT | F_MONO | F_ADJUST);
        area20(dc, r.left, r.top, r.right, r.bottom, SC(COLOR_BTNFACE));
    } else if (st & S_FLAT) rexui_DrawEdge(dc, &r, edge, F_RECT | F_MIDDLE | F_FLAT);
    else rexui_DrawEdge(dc, &r, edge, F_RECT | F_MIDDLE | (scroll ? 0 : F_SOFT));
}

static BOOL caption20(HDC dc, LPRECT rc, UINT st)
{
    /* the kind is the low three bits, 5..7 being 1..3 again; other low bits
     * (Firefox passes DFCS_BUTTONPUSH with its caption buttons) do not count */
    RECT q; int s = square20(rc, &q), kind = (st & 7) > 4 ? (int)(st & 7) - 4 : (int)(st & 7);
    void (*draw)(const G20 *);
    switch (kind) {
    case 0: draw = g_close; break;
    case 1: draw = g_min; break;
    case 2: draw = g_max; break;
    case 3: draw = g_restore; break;
    case 4: draw = g_help; break;
    default: return FALSE;
    }
    face20(dc, rc, st, 0);
    if (s >= 5) glyph20(dc, &q, s, st, draw);
    return TRUE;
}

static void g_up(const G20 *g)
{
    const signed char *r = ROW(ui20_up, g->s);
    if (r) tri20(g->dc, g->ox + r[0], g->oy + r[1], r[2], 0, g->c);
    else { int n = g->s / 3 - 1; if (n < 1) n = 1; tri20(g->dc, g->ox + (g->s - 1) / 2, g->oy + (g->s - n) / 2, n, 0, g->c); }
}
static void g_down(const G20 *g)
{
    const signed char *r = ROW(ui20_down, g->s);
    if (r) tri20(g->dc, g->ox + r[0], g->oy + r[1], r[2], 1, g->c);
    else { int n = g->s / 3 - 1; if (n < 1) n = 1; tri20(g->dc, g->ox + (g->s - 1) / 2, g->oy + (g->s - n) / 2 + n - 1, n, 1, g->c); }
}
static void g_left(const G20 *g)
{
    const signed char *r = ROW(ui20_left, g->s);
    if (r) tri20(g->dc, g->ox + r[0], g->oy + r[1], r[2], 2, g->c);
    else { int n = g->s / 3 - 1; if (n < 1) n = 1; tri20(g->dc, g->ox + (g->s - n) / 2, g->oy + (g->s - 1) / 2, n, 2, g->c); }
}
static void g_right(const G20 *g)
{
    const signed char *r = ROW(ui20_right, g->s);
    if (r) tri20(g->dc, g->ox + r[0], g->oy + r[1], r[2], 3, g->c);
    else { int n = g->s / 3 - 1; if (n < 1) n = 1; tri20(g->dc, g->ox + (g->s - n) / 2 + n - 1, g->oy + (g->s - 1) / 2, n, 3, g->c); }
}

static BOOL scroll20(HDC dc, LPRECT rc, UINT st)
{
    RECT q; int kind = st & 3, s;                    /* the direction; bit 4 (the combo box arrow) changes nothing */
    void (*draw)(const G20 *);
    if (st & 8 /* DFCS_SCROLLSIZEGRIP */) {
        /* three diagonal ridges in the bottom right corner; every s / 4
         * pixels: a gap, the shadow, one highlight line (black lines on the
         * window colour for the flat and mono looks) */
        int flat = (st & (S_FLAT | S_MONO)) != 0, p, gap, i, d;
        COLORREF hi = flat ? SC(COLOR_WINDOWFRAME) : SC(COLOR_BTNHIGHLIGHT), sh = flat ? SC(COLOR_WINDOWFRAME) : SC(COLOR_BTNSHADOW);
        s = square20(rc, &q);
        area20(dc, rc->left, rc->top, rc->right, rc->bottom, SC(flat ? COLOR_WINDOW : COLOR_BTNFACE));
        p = s / 4; if (p < 2) p = 2;
        gap = p >= 8 ? 2 : p >= 4 ? 1 : 0;
        for (d = 0; d < 3 * p && d < s; d++) {
            int ph = d % p; COLORREF c;
            if (ph < gap) continue;
            c = ph == p - 1 ? hi : sh;
            for (i = 0; i <= d; i++) {
                int x = rc->right - 1 - (d - i), y = rc->bottom - 1 - i;
                bar20(dc, x, y, x + 1, y + 1, c);
            }
        }
        return TRUE;
    }
    switch (kind) {
    case 0: draw = g_up; break;
    case 1: draw = g_down; break;                     /* down, and the combo box's arrow (5) */
    case 2: draw = g_left; break;
    default: draw = g_right; break;
    }
    face20(dc, rc, st, 1);
    s = square20(rc, &q);
    if (s >= 5) glyph20(dc, &q, s, st, draw);
    return TRUE;
}

static BOOL menu20(HDC dc, LPRECT rc, UINT st)
{
    /* black on white, as the menu code wants them (it colours them itself) */
    RECT q; int s = square20(rc, &q), kind = st & 3; COLORREF k = RGB(0, 0, 0);      /* DFCS_MENUARROWRIGHT (4) is the arrow too */
    const signed char *t;
    area20(dc, rc->left, rc->top, rc->right, rc->bottom, RGB(255, 255, 255));
    switch (kind) {
    case 0:                                           /* DFCS_MENUARROW */
        t = MROW(ui20_marrow, s);
        if (t) tri20(dc, q.left + t[0], q.top + t[1], t[2], 3, k);
        else { int n = (s + 2) / 4; if (n < 2) n = 2; tri20(dc, q.left + (s - n) / 2 + n - 1, q.top + (s - 1) / 2, n, 3, k); }
        break;
    case 1: case 3:                                   /* DFCS_MENUCHECK */
        t = MROW(ui20_mcheck, s);
        if (t) check20(dc, q.left + t[0], q.top + t[1], t[2], t[3], t[4], k);
        else { int v = s / 6, nl = s / 3, th = s >= 19 ? 4 : 3; if (v < 1) v = 1; check20(dc, q.left + (s - (v + 1 + nl)) / 2, q.top + (s - (nl + th)) / 2, v, nl, th, k); }
        break;
    case 2: {                                         /* DFCS_MENUBULLET */
        int x, y, w;
        t = MROW(ui20_mdot, s);
        if (t) { x = t[0]; y = t[1]; w = t[2]; } else { w = s / 3; if (w < 2) w = 2; x = y = (s - w) / 2; }
        bar20(dc, q.left + x, q.top + y, q.left + x + w, q.top + y + w, k);
        if (w >= 4) {                                 /* rounded: the corners stay white */
            COLORREF wt = RGB(255, 255, 255); int ax = q.left + x, ay = q.top + y;
            bar20(dc, ax, ay, ax + 1, ay + 1, wt); bar20(dc, ax + w - 1, ay, ax + w, ay + 1, wt);
            bar20(dc, ax, ay + w - 1, ax + 1, ay + w, wt); bar20(dc, ax + w - 1, ay + w - 1, ax + w, ay + w, wt);
        }
        break; }
    }
    return TRUE;
}

BOOL rexui_DrawFrameControl(HDC dc, LPRECT rc, UINT type, UINT st)
{
    if (!rc) return FALSE;
    switch (type) {
    case 1: return caption20(dc, rc, st);             /* DFC_CAPTION */
    case 2: return menu20(dc, rc, st);                /* DFC_MENU    */
    case 3: return scroll20(dc, rc, st);              /* DFC_SCROLL  */
    case 4:                                           /* DFC_BUTTON  */
        if (st & 0x10) return push20(dc, rc, st);
        if (st & 7) return radio20(dc, rc, st);       /* radio button, its image, its mask */
        return checkbox20(dc, rc, st);                /* check box, 3-state */
    }
    /* no such control: NT 4.0 leaves a blank raised button and reports failure */
    { RECT r = *rc; rexui_DrawEdge(dc, &r, E_RO | E_RI, F_RECT | F_MIDDLE | F_SOFT); }
    return FALSE;
}
