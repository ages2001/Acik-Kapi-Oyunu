/*
 * rexggo.h - GetGlyphOutline: pictures with grey levels and outlines with
 *            cubic curves, made from the outline every system gives
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   GGO_BITMAP (1), GGO_NATIVE (2)        every Windows
 *   GGO_BEZIER (3)                        Windows 2000 and later
 *   GGO_GRAY2 / 4 / 8_BITMAP (4, 5, 6)    Windows 95, NT 4.0 and later
 *
 * Measured on NT 3.1: formats above 2 fail.  GDI+ (Wine's, REX's own) draws
 * all text into bitmaps with GGO_GRAY8_BITMAP and makes text paths with
 * GGO_BEZIER, so that nothing was drawn at all.
 *
 * Grey: the outline (fitted to the pixels at the size asked for, as the
 * system's own rasteriser does it) is filled by its winding number at 2x2,
 * 4x4 or 8x8 points of every pixel; the number of points inside is the value
 * (0-4, 0-16, 0-64).  Curves: a quadratic one with the points p0, q, p2 is
 * the cubic one p0, p0+2/3(q-p0), p2+2/3(q-p2), p2.
 *
 * Shared by REXSHIM (NT) and REXUNI (the W function of Windows 9x).
 */
#ifndef REXGGO_H
#define REXGGO_H

#ifndef TT_PRIM_CSPLINE
#define TT_PRIM_CSPLINE 3
#endif
#define RXG_ERR 0xFFFFFFFFUL
typedef __int64 RXG_I64;

/* the system's answer for one glyph in another format */
typedef DWORD (*RXG_GET)(void *ctx, UINT fmt, LPGLYPHMETRICS gm, DWORD cb, void *buf);

#define RXG_L(f) (*(const LONG *)&(f))              /* FIXED as one 16.16 number */

static BYTE *rxg_native(RXG_GET get, void *ctx, LPGLYPHMETRICS gm, DWORD *len)
{
    DWORD n = get(ctx, GGO_NATIVE, gm, 0, NULL); BYTE *b;
    *len = n;
    if (n == RXG_ERR || !n) return NULL;
    b = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n + 16);
    if (!b) { *len = RXG_ERR; return NULL; }
    if (get(ctx, GGO_NATIVE, gm, n, b) == RXG_ERR) { HeapFree(GetProcessHeap(), 0, b); *len = RXG_ERR; return NULL; }
    return b;
}

/* ---- GGO_BEZIER ---------------------------------------------------------- */
static void rxg_third(POINTFX *r, const POINTFX *p, const POINTFX *q)      /* p + 2/3 (q - p) */
{
    LONG x = (LONG)(((RXG_I64)RXG_L(p->x) + 2 * (RXG_I64)RXG_L(q->x)) / 3), y = (LONG)(((RXG_I64)RXG_L(p->y) + 2 * (RXG_I64)RXG_L(q->y)) / 3);
    *(LONG *)&r->x = x; *(LONG *)&r->y = y;
}
static void rxg_mid(POINTFX *r, const POINTFX *p, const POINTFX *q)
{
    LONG x = (LONG)(((RXG_I64)RXG_L(p->x) + RXG_L(q->x)) / 2), y = (LONG)(((RXG_I64)RXG_L(p->y) + RXG_L(q->y)) / 2);
    *(LONG *)&r->x = x; *(LONG *)&r->y = y;
}
/* writes to out (or only counts, out == NULL); returns the bytes of the whole outline */
static DWORD rxg_cubic(const BYTE *b, DWORD n, BYTE *out)
{
    DWORD o = 0, i = 0;
    while (i + sizeof(TTPOLYGONHEADER) <= n) {
        const TTPOLYGONHEADER *h = (const TTPOLYGONHEADER *)(b + i); DWORD e = i + h->cb, o0 = o, k;
        POINTFX p = h->pfxStart;
        if (h->cb < sizeof(TTPOLYGONHEADER) || e > n) break;
        if (out) *(TTPOLYGONHEADER *)(out + o) = *h;
        o += sizeof(TTPOLYGONHEADER);
        k = i + sizeof(TTPOLYGONHEADER);
        while (k + 4 <= e) {
            const TTPOLYCURVE *c = (const TTPOLYCURVE *)(b + k); DWORD m = c->cpfx, j;
            if (!m || k + 4 + m * sizeof(POINTFX) > e) break;
            if (c->wType != TT_PRIM_QSPLINE || m < 2) {
                if (out) memcpy(out + o, c, 4 + m * sizeof(POINTFX));
                o += 4 + m * sizeof(POINTFX);
            } else {
                TTPOLYCURVE *w = (TTPOLYCURVE *)(out + o);
                if (out) { w->wType = TT_PRIM_CSPLINE; w->cpfx = (WORD)(3 * (m - 1)); }
                for (j = 0; j + 1 < m; j++) {
                    POINTFX q = c->apfx[j], t;
                    if (j + 2 == m) t = c->apfx[m - 1]; else rxg_mid(&t, &q, &c->apfx[j + 1]);
                    if (out) { rxg_third(&w->apfx[3 * j], &p, &q); rxg_third(&w->apfx[3 * j + 1], &t, &q); w->apfx[3 * j + 2] = t; }
                    p = t;
                }
                o += 4 + 3 * (m - 1) * sizeof(POINTFX);
            }
            p = c->apfx[m - 1];
            k += 4 + m * sizeof(POINTFX);
        }
        if (out) ((TTPOLYGONHEADER *)(out + o0))->cb = o - o0;
        i = e;
    }
    return o;
}
static DWORD rexggo_bezier(RXG_GET get, void *ctx, LPGLYPHMETRICS gm, DWORD cb, void *buf)
{
    DWORD n, r; BYTE *b = rxg_native(get, ctx, gm, &n);
    if (!b) return n;
    r = rxg_cubic(b, n, NULL);
    if (buf && cb) { if (cb < r) r = RXG_ERR; else rxg_cubic(b, n, (BYTE *)buf); }
    HeapFree(GetProcessHeap(), 0, b);
    return r;
}

/* ---- GGO_GRAYx_BITMAP ---------------------------------------------------- */
typedef struct { LONG x0, y0, x1, y1; } RXG_EDGE;
typedef struct { LONG x; int dir; } RXG_CROSS;
typedef struct { RXG_EDGE *e; DWORD n; LONG xmin, xmax, ymin, ymax; } RXG_EDGES;

static void rxg_line(RXG_EDGES *s, LONG x0, LONG y0, LONG x1, LONG y1)
{
    if (!s->n && !s->e) { s->xmin = s->xmax = x0; s->ymin = s->ymax = y0; }
    if (s->e) { RXG_EDGE *e = s->e + s->n; e->x0 = x0; e->y0 = y0; e->x1 = x1; e->y1 = y1; }
    else {
        if (x0 < s->xmin) s->xmin = x0; if (x0 > s->xmax) s->xmax = x0; if (x1 < s->xmin) s->xmin = x1; if (x1 > s->xmax) s->xmax = x1;
        if (y0 < s->ymin) s->ymin = y0; if (y0 > s->ymax) s->ymax = y0; if (y1 < s->ymin) s->ymin = y1; if (y1 > s->ymax) s->ymax = y1;
    }
    s->n++;
}
static void rxg_quad(RXG_EDGES *s, LONG x0, LONG y0, LONG xq, LONG yq, LONG x1, LONG y1)
{
    RXG_I64 dx = (RXG_I64)x0 - 2 * (RXG_I64)xq + x1, dy = (RXG_I64)y0 - 2 * (RXG_I64)yq + y1; LONG d, i, n = 1, px = x0, py = y0;
    if (dx < 0) dx = -dx; if (dy < 0) dy = -dy; if (dy > dx) dx = dy;
    d = (LONG)((dx * 12) >> 16);                         /* off by less than 1/32 pixel: 8 |p0 - 2q + p1| < n * n */
    while (n * n < d && n < 64) n++;
    for (i = 1; i <= n; i++) {
        RXG_I64 a = (RXG_I64)(n - i) * (n - i), b = 2 * (RXG_I64)i * (n - i), c = (RXG_I64)i * i, q = (RXG_I64)n * n;
        LONG x = i == n ? x1 : (LONG)((a * x0 + b * xq + c * x1) / q), y = i == n ? y1 : (LONG)((a * y0 + b * yq + c * y1) / q);
        rxg_line(s, px, py, x, y); px = x; py = y;
    }
}
static void rxg_edges(const BYTE *b, DWORD n, RXG_EDGES *s)
{
    DWORD i = 0;
    s->n = 0;
    while (i + sizeof(TTPOLYGONHEADER) <= n) {
        const TTPOLYGONHEADER *h = (const TTPOLYGONHEADER *)(b + i); DWORD e = i + h->cb, k = i + sizeof(TTPOLYGONHEADER);
        LONG sx = RXG_L(h->pfxStart.x), sy = RXG_L(h->pfxStart.y), x = sx, y = sy;
        if (h->cb < sizeof(TTPOLYGONHEADER) || e > n) break;
        while (k + 4 <= e) {
            const TTPOLYCURVE *c = (const TTPOLYCURVE *)(b + k); DWORD m = c->cpfx, j;
            if (!m || k + 4 + m * sizeof(POINTFX) > e) break;
            if (c->wType == TT_PRIM_QSPLINE && m > 1)
                for (j = 0; j + 1 < m; j++) {
                    LONG qx = RXG_L(c->apfx[j].x), qy = RXG_L(c->apfx[j].y), ex, ey;
                    if (j + 2 == m) { ex = RXG_L(c->apfx[m - 1].x); ey = RXG_L(c->apfx[m - 1].y); }
                    else { ex = (LONG)(((RXG_I64)qx + RXG_L(c->apfx[j + 1].x)) / 2); ey = (LONG)(((RXG_I64)qy + RXG_L(c->apfx[j + 1].y)) / 2); }
                    rxg_quad(s, x, y, qx, qy, ex, ey); x = ex; y = ey;
                }
            else
                for (j = 0; j < m; j++) { LONG ex = RXG_L(c->apfx[j].x), ey = RXG_L(c->apfx[j].y); rxg_line(s, x, y, ex, ey); x = ex; y = ey; }
            k += 4 + m * sizeof(POINTFX);
        }
        if (x != sx || y != sy) rxg_line(s, x, y, sx, sy);
        i = e;
    }
}
static LONG rxg_floor(LONG v) { return v >> 16; }
static LONG rxg_ceil(LONG v) { return (LONG)(((RXG_I64)v + 0xFFFF) >> 16); }

static void rxg_fill(const RXG_EDGES *s, RXG_CROSS *c, LONG left, LONG top, LONG w, LONG h, int sub, BYTE *out, DWORD pitch)
{
    LONG k, step = 65536L / sub, half = step / 2, all = w * sub; DWORD i;
    for (k = 0; k < h * sub; k++) {
        RXG_I64 yy = (RXG_I64)top * 65536 - (RXG_I64)k * step - half; LONG Y = (LONG)yy, n = 0, j, wind = 0; BYTE *row = out + (k / sub) * pitch;
        for (i = 0; i < s->n; i++) {
            const RXG_EDGE *e = s->e + i; int up;
            if (e->y0 <= Y && Y < e->y1) up = 1; else if (e->y1 <= Y && Y < e->y0) up = -1; else continue;
            {   LONG x = (LONG)(e->x0 + ((RXG_I64)Y - e->y0) * ((RXG_I64)e->x1 - e->x0) / ((RXG_I64)e->y1 - e->y0));
                for (j = n; j > 0 && c[j - 1].x > x; j--) c[j] = c[j - 1];
                c[j].x = x; c[j].dir = up; n++;
            }
        }
        for (j = 0; j + 1 < n; j++) {
            RXG_I64 a, b; LONG p, q;
            wind += c[j].dir;
            if (!wind) continue;
            a = (RXG_I64)c[j].x - (RXG_I64)left * 65536 - half; b = (RXG_I64)c[j + 1].x - (RXG_I64)left * 65536 - half;
            p = a <= 0 ? 0 : (LONG)((a + step - 1) / step); q = b <= 0 ? 0 : (LONG)((b + step - 1) / step);      /* the points in [a, b) */
            if (q > all) q = all;
            for (; p < q; p++) row[p / sub]++;
        }
    }
}
static DWORD rexggo_gray(RXG_GET get, void *ctx, UINT fmt, LPGLYPHMETRICS gm, DWORD cb, void *buf)
{
    int sub = fmt == 4 ? 2 : fmt == 5 ? 4 : 8; DWORD n, r, pitch; BYTE *b; RXG_EDGES s; LONG l, t, w, h;
    b = rxg_native(get, ctx, gm, &n);
    if (!b) return n;                                    /* an error, or a glyph without a picture (a space) */
    s.e = NULL; rxg_edges(b, n, &s);
    if (!s.n) { HeapFree(GetProcessHeap(), 0, b); return 0; }
    l = rxg_floor(s.xmin); t = rxg_ceil(s.ymax); w = rxg_ceil(s.xmax) - l; h = t - rxg_floor(s.ymin);
    if (w < 1) w = 1; if (h < 1) h = 1;
    pitch = (DWORD)((w + 3) & ~3); r = pitch * (DWORD)h;
    if (gm) { gm->gmBlackBoxX = (UINT)w; gm->gmBlackBoxY = (UINT)h; gm->gmptGlyphOrigin.x = l; gm->gmptGlyphOrigin.y = t; }
    if (buf && cb) {
        if (cb < r) r = RXG_ERR;
        else {
            DWORD m = s.n;
            s.e = (RXG_EDGE *)HeapAlloc(GetProcessHeap(), 0, m * (sizeof(RXG_EDGE) + sizeof(RXG_CROSS)) + 16);
            if (!s.e) r = RXG_ERR;
            else {
                rxg_edges(b, n, &s);
                memset(buf, 0, r); rxg_fill(&s, (RXG_CROSS *)(s.e + m), l, t, w, h, sub, (BYTE *)buf, pitch);
                HeapFree(GetProcessHeap(), 0, s.e);
            }
        }
    }
    HeapFree(GetProcessHeap(), 0, b);
    return r;
}
#endif
