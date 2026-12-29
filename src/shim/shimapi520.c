/*
 * shimapi520.c - RetroExtender shim, batch 520: two geometries of Direct2D
 *                made into one, and what a geometry covers
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   CombineWithGeometry   union, intersection, exclusive or, difference
 *   Outline               the border of what is filled, without crossings
 *   Widen                 the area a line of a width covers
 *   Tessellate            the filled area as triangles
 *   CompareWithGeometry   apart, inside, around, across
 *   D2D1GetGradientMeshInteriorPointsFromCoonsPatch
 *   CreateDirect3D11DeviceFromDXGIDevice, CreateDirect3D11SurfaceFromDXGISurface
 *
 * All curves become lines first (Simplify).  Every line is cut where it meets
 * another one; of the pieces those stay that have the wanted area on one side
 * only, and they are put together to closed figures.  That needs no order of
 * events and no special case for lines that lie on each other.
 */
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "rex.h"
#include "shimhost.h"
#ifndef REXAPI
#define REXAPI
#endif
#define VT(p, n) (((void **)*(void **)(p))[n])
#define MAXE 6000
typedef struct { double x, y; } PD;
typedef struct { float x, y; } P2;
typedef struct { PD a, b; int s; } ED;                       /* s: of which of the two */
typedef struct { void *const *v; ED *e; int n, cap, s, bad, mode[2], hollow; PD at, st; } CK;                  /* a sink that keeps the lines */
static void *get(DWORD n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n ? n : 1); }
static void drop(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static void put(CK *k, PD a, PD b)
{
    if (a.x == b.x && a.y == b.y) return; if (k->n >= MAXE) { k->bad = 1; return; }
    if (k->n >= k->cap) { int c = k->cap * 2 + 64; ED *e = (ED *)get(c * sizeof(ED)); if (!e) { k->bad = 1; return; } if (k->n) memcpy(e, k->e, k->n * sizeof(ED)); drop(k->e); k->e = e; k->cap = c; }
    k->e[k->n].a = a; k->e[k->n].b = b; k->e[k->n++].s = k->s;
}
static HRESULT WINAPI c_qi(CK *k, const GUID *i, void **o) { (void)i; *o = k; return S_OK; }
static ULONG WINAPI c_ref(CK *k) { (void)k; return 1; }
static void WINAPI c_mode(CK *k, int m) { k->mode[k->s] = m; }
static void WINAPI c_flags(CK *k, int f) { (void)k; (void)f; }
static void WINAPI c_begin(CK *k, float x, float y, int how) { k->hollow = how; k->at.x = k->st.x = x; k->at.y = k->st.y = y; }
static void to(CK *k, double x, double y) { PD b; b.x = x; b.y = y; if (!k->hollow) put(k, k->at, b); k->at = b; }
static void WINAPI c_lines(CK *k, const P2 *p, UINT n) { while (n--) { to(k, p->x, p->y); p++; } }
static void WINAPI c_curves(CK *k, const P2 *p, UINT n) { while (n--) { to(k, p[2].x, p[2].y); p += 3; } }
static void WINAPI c_end(CK *k, int how) { (void)how; to(k, k->st.x, k->st.y); }
static HRESULT WINAPI c_close(CK *k) { (void)k; return S_OK; }
static void *const V_CK[] = { (void *)c_qi, (void *)c_ref, (void *)c_ref, (void *)c_mode, (void *)c_flags, (void *)c_begin, (void *)c_lines, (void *)c_curves, (void *)c_end, (void *)c_close };
static HRESULT take(CK *k, void *g, int s, const float *m, float tol) { k->v = V_CK; k->s = s; return ((HRESULT (WINAPI *)(void *, int, const float *, float, void *))VT(g, 9))(g, 1, m, tol > 0 ? tol : 0.25f, k); }

/* ---- the pieces that have the area on one side only ----------------------------------------------- */
static int within(const CK *k, int s, double x, double y)
{
    int i, w = 0, c = 0; const ED *e = k->e;
    for (i = 0; i < k->n; i++, e++) if (e->s == s && (e->a.y > y) != (e->b.y > y) && x < (e->b.x - e->a.x) * (y - e->a.y) / (e->b.y - e->a.y) + e->a.x) { c = !c; w += e->b.y > e->a.y ? 1 : -1; }
    return k->mode[s] ? w != 0 : c;
}
static int wanted(const CK *k, int op, double x, double y)
{
    int a = within(k, 0, x, y), b; if (op == 0 && a) return 1; if ((op == 1 || op == 3) && !a) return 0; b = within(k, 1, x, y);
    return op == 0 ? b : op == 1 ? b : op == 2 ? a != b : !b;
}
static int by_d(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }
static int by_a(const void *a, const void *b) { const ED *x = (const ED *)a, *y = (const ED *)b; return x->a.x < y->a.x ? -1 : x->a.x > y->a.x ? 1 : x->a.y < y->a.y ? -1 : x->a.y > y->a.y ? 1 : 0; }
static double g_q;                                           /* how fine places are told apart */
static PD snap(double x, double y) { PD p; p.x = floor(x / g_q + 0.5) * g_q; p.y = floor(y / g_q + 0.5) * g_q; return p; }
static int same(PD a, PD b) { return fabs(a.x - b.x) < g_q * 1.5 && fabs(a.y - b.y) < g_q * 1.5; }
static ED *pieces(CK *k, int op, int *count)                 /* each with the area on its left */
{
    ED *r = NULL; int n = 0, cap = 0, i, j, t; double *at, hi = 1; for (i = 0; i < k->n; i++) { double v = fabs(k->e[i].a.x) + fabs(k->e[i].a.y); if (v > hi) hi = v; } g_q = hi * 1e-6; *count = 0;
    for (i = 0; i < k->n; i++) { k->e[i].a = snap(k->e[i].a.x, k->e[i].a.y); k->e[i].b = snap(k->e[i].b.x, k->e[i].b.y); }
    if ((at = (double *)get((k->n * 2 + 4) * sizeof(double))) == NULL) return NULL;
    for (i = 0; i < k->n; i++) {
        PD a = k->e[i].a, b = k->e[i].b; double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy; int m = 0; if (l2 <= 0) continue; at[m++] = 0; at[m++] = 1;
        for (j = 0; j < k->n; j++) if (j != i) {
            PD c = k->e[j].a, d = k->e[j].b; double ex = d.x - c.x, ey = d.y - c.y, z = dx * ey - dy * ex, u, v; if ((c.x > a.x && c.x > b.x && d.x > a.x && d.x > b.x) || (c.x < a.x && c.x < b.x && d.x < a.x && d.x < b.x) || (c.y > a.y && c.y > b.y && d.y > a.y && d.y > b.y) || (c.y < a.y && c.y < b.y && d.y < a.y && d.y < b.y)) continue;
            if (fabs(z) > 1e-12 * l2) { u = ((c.x - a.x) * ey - (c.y - a.y) * ex) / z; v = ((c.x - a.x) * dy - (c.y - a.y) * dx) / z; if (u > 0 && u < 1 && v >= -1e-9 && v <= 1 + 1e-9) at[m++] = u; }
            else for (t = 0; t < 2; t++) { PD q = t ? d : c; if (fabs((q.x - a.x) * dy - (q.y - a.y) * dx) / sqrt(l2) < g_q * 2) { u = ((q.x - a.x) * dx + (q.y - a.y) * dy) / l2; if (u > 0 && u < 1 && m < k->n * 2 + 3) at[m++] = u; } }          /* one lies on the other */
        }
        qsort(at, m, sizeof *at, by_d);
        for (j = 0; j + 1 < m; j++) {
            PD p = snap(a.x + dx * at[j], a.y + dy * at[j]), q = snap(a.x + dx * at[j + 1], a.y + dy * at[j + 1]); double mx, my, nx, ny, l; int le, ri; if (same(p, q)) continue;
            mx = (p.x + q.x) / 2; my = (p.y + q.y) / 2; nx = q.y - p.y; ny = p.x - q.x; l = sqrt(nx * nx + ny * ny); nx *= g_q * 8 / l; ny *= g_q * 8 / l; le = wanted(k, op, mx - nx, my - ny); ri = wanted(k, op, mx + nx, my + ny); if (le == ri) continue;
            for (t = 0; t < n; t++) if ((same(r[t].a, p) && same(r[t].b, q)) || (same(r[t].a, q) && same(r[t].b, p))) break; if (t < n) continue;          /* both have it */
            if (n >= cap) { int c = cap * 2 + 64; ED *e = (ED *)get(c * sizeof(ED)); if (!e) { drop(r); drop(at); return NULL; } if (n) memcpy(e, r, n * sizeof(ED)); drop(r); r = e; cap = c; }
            r[n].a = le ? p : q; r[n].b = le ? q : p; r[n++].s = 0;
        }
    }
    drop(at); *count = n; if (!r) r = (ED *)get(sizeof(ED)); return r;
}
static void tell(ED *e, int n, void *sink)                   /* put together, to the sink */
{
    int i, j, left = n; P2 *p = (P2 *)get((n + 1) * sizeof(P2)); if (!p) return; qsort(e, n, sizeof *e, by_a);
    ((void (WINAPI *)(void *, int))VT(sink, 3))(sink, 0);
    for (i = 0; i < n && left > 0; i++) if (!e[i].s) {
        PD st = e[i].a, at = e[i].b, dir; int c = 0; e[i].s = 1; left--; p[c].x = (float)st.x; p[c++].y = (float)st.y; dir.x = at.x - st.x; dir.y = at.y - st.y;
        while (!same(at, st)) {
            int best = -1; double turn = -10; for (j = 0; j < n; j++) if (!e[j].s && same(e[j].a, at)) { double ux = e[j].b.x - at.x, uy = e[j].b.y - at.y, w = atan2(dir.x * uy - dir.y * ux, dir.x * ux + dir.y * uy); if (w > turn) { turn = w; best = j; } }
            if (best < 0) break; { double ux = e[best].b.x - at.x, uy = e[best].b.y - at.y; if (fabs(dir.x * uy - dir.y * ux) > 1e-7 * (fabs(dir.x) + fabs(dir.y)) * (fabs(ux) + fabs(uy)) && c < n) { p[c].x = (float)at.x; p[c++].y = (float)at.y; } dir.x = ux; dir.y = uy; } e[best].s = 1; left--; at = e[best].b;
        }
        if (c < 3) continue; ((void (WINAPI *)(void *, float, float, int))VT(sink, 5))(sink, p[0].x, p[0].y, 0); ((void (WINAPI *)(void *, const P2 *, UINT))VT(sink, 6))(sink, p + 1, (UINT)(c - 1)); ((void (WINAPI *)(void *, int))VT(sink, 8))(sink, 1);
    }
    drop(p);
}
static HRESULT combine(void *g, void *h, int op, const float *mh, const float *m, float tol, void *sink)
{
    CK k; ED *r; int n; HRESULT hr; memset(&k, 0, sizeof k); if (FAILED(hr = take(&k, g, 0, m, tol)) || (h && FAILED(hr = take(&k, h, 1, mh, tol)))) { drop(k.e); return hr; } if (k.bad) { drop(k.e); return E_OUTOFMEMORY; }
    r = pieces(&k, op, &n); drop(k.e); if (!r) return E_OUTOFMEMORY; tell(r, n, sink); drop(r); return S_OK;
}
static double area_of(void *g, void *h, int op, const float *mh, float tol)
{ CK k; ED *r; int n, i; double a = 0; memset(&k, 0, sizeof k); if (FAILED(take(&k, g, 0, NULL, tol)) || FAILED(take(&k, h, 1, mh, tol)) || k.bad) { drop(k.e); return -1; } r = pieces(&k, op, &n); drop(k.e); if (!r) return -1; for (i = 0; i < n; i++) a += r[i].a.x * r[i].b.y - r[i].b.x * r[i].a.y; drop(r); return fabs(a) / 2; }

HRESULT rexsh_d2_combine(void *g, void *h, int op, const float *mh, float tol, void *sink) { if (!h || !sink || op < 0 || op > 3) return E_INVALIDARG; return combine(g, h, op, mh, NULL, tol, sink); }
HRESULT rexsh_d2_outline(void *g, const float *m, float tol, void *sink) { if (!sink) return E_INVALIDARG; return combine(g, NULL, 0, NULL, m, tol, sink); }
HRESULT rexsh_d2_compare(void *g, void *h, const float *mh, float tol, int *rel)
{ double i, a, b; if (!h || !rel) return E_INVALIDARG; *rel = 0; i = area_of(g, h, 1, mh, tol); if (i < 0) return E_OUTOFMEMORY; a = area_of(g, h, 3, mh, tol); b = area_of(g, h, 2, mh, tol) - a; *rel = i < 1e-6 ? 1 : a < 1e-6 * i ? 2 : b < 1e-6 * i ? 3 : 4; return S_OK; }
HRESULT rexsh_d2_triangles(void *g, const float *m, float tol, void *sink)               /* in stripes from one height to the next */
{
    CK k; ED *r; int n, i, j, c; double *y; HRESULT hr; if (!sink) return E_INVALIDARG; memset(&k, 0, sizeof k); if (FAILED(hr = take(&k, g, 0, m, tol))) { drop(k.e); return hr; } if (k.bad) { drop(k.e); return E_OUTOFMEMORY; }
    r = pieces(&k, 0, &n); drop(k.e); if (!r) return E_OUTOFMEMORY; y = (double *)get((n * 4 + 2) * sizeof(double)); if (!y) { drop(r); return E_OUTOFMEMORY; }
    for (i = 0; i < n; i++) { y[i * 2] = r[i].a.y; y[i * 2 + 1] = r[i].b.y; } qsort(y, n * 2, sizeof *y, by_d);
    for (i = 0; i + 1 < n * 2; i++) {
        double t = y[i], b = y[i + 1], mid = (t + b) / 2, *x = y + n * 2; int *w; if (b - t < g_q) continue; w = (int *)get(n * sizeof(int)); if (!w) break;
        for (j = c = 0; j < n; j++) if ((r[j].a.y > mid) != (r[j].b.y > mid)) { double q = r[j].a.x + (r[j].b.x - r[j].a.x) * (mid - r[j].a.y) / (r[j].b.y - r[j].a.y); int z = c++; while (z > 0 && x[z - 1] > q) { x[z] = x[z - 1]; w[z] = w[z - 1]; z--; } x[z] = q; w[z] = j; }
        for (j = 0; j + 1 < c; j += 2) { P2 f[6]; const ED *l = &r[w[j]], *q = &r[w[j + 1]];
#define AT(e, h) (float)((e)->a.x + ((e)->b.x - (e)->a.x) * ((h) - (e)->a.y) / ((e)->b.y - (e)->a.y))
            f[0].x = AT(l, t); f[1].x = f[3].x = AT(q, t); f[2].x = f[5].x = AT(l, b); f[4].x = AT(q, b); f[0].y = f[1].y = f[3].y = (float)t; f[2].y = f[4].y = f[5].y = (float)b; ((void (WINAPI *)(void *, const P2 *, UINT))VT(sink, 3))(sink, f, 2); }
        drop(w);
    }
    drop(y); drop(r); return S_OK;
}

/* ---- the area a line covers ------------------------------------------------------------------------ */
typedef struct { void *const *v; CK *k; double h; int cap, join; double miter; PD *p; int n, room; } WK;
static HRESULT WINAPI w_qi(WK *k, const GUID *i, void **o) { (void)i; *o = k; return S_OK; }
static ULONG WINAPI w_ref(WK *k) { (void)k; return 1; }
static void WINAPI w_mode(WK *k, int m) { (void)k; (void)m; }
static void poly(CK *k, const PD *p, int n)                  /* always turning the same way: the pieces add up */
{ double a = 0; int i; for (i = 0; i < n; i++) a += p[i].x * p[(i + 1) % n].y - p[(i + 1) % n].x * p[i].y; for (i = 0; i < n; i++) if (a > 0) put(k, p[i], p[(i + 1) % n]); else put(k, p[(i + 1) % n], p[i]); }
static void disc(CK *k, PD c, double r) { PD p[24]; int i, n = r < 2 ? 8 : r < 8 ? 16 : 24; for (i = 0; i < n; i++) { p[i].x = c.x + r * cos(i * 6.283185307179586 / n); p[i].y = c.y + r * sin(i * 6.283185307179586 / n); } poly(k, p, n); }
static void WINAPI w_point(WK *k, double x, double y)
{ if (k->n && k->p[k->n - 1].x == x && k->p[k->n - 1].y == y) return; if (k->n >= k->room) { int c = k->room * 2 + 64; PD *p = (PD *)get(c * sizeof(PD)); if (!p) { k->k->bad = 1; return; } if (k->n) memcpy(p, k->p, k->n * sizeof(PD)); drop(k->p); k->p = p; k->room = c; } k->p[k->n].x = x; k->p[k->n++].y = y; }
static void WINAPI w_begin(WK *k, float x, float y, int how) { (void)how; k->n = 0; w_point(k, x, y); }
static void WINAPI w_lines(WK *k, const P2 *p, UINT n) { while (n--) { w_point(k, p->x, p->y); p++; } }
static void WINAPI w_curves(WK *k, const P2 *p, UINT n) { while (n--) { w_point(k, p[2].x, p[2].y); p += 3; } }
static void WINAPI w_end(WK *k, int closed)
{
    int i, n; double h = k->h; if (closed && k->n > 1 && k->p[0].x == k->p[k->n - 1].x && k->p[0].y == k->p[k->n - 1].y) k->n--; n = k->n; if (n == 1 && k->cap == 2) disc(k->k, k->p[0], h);
    for (i = 0; i + (closed ? 0 : 1) < n && n > 1; i++) {
        PD a = k->p[i], b = k->p[(i + 1) % n], q[4]; double dx = b.x - a.x, dy = b.y - a.y, l = sqrt(dx * dx + dy * dy), nx, ny; if (l <= 0) continue; dx /= l; dy /= l; nx = -dy * h; ny = dx * h;
        if (!closed && k->cap == 1) { if (i == 0) { a.x -= dx * h; a.y -= dy * h; } if (i == n - 2) { b.x += dx * h; b.y += dy * h; } }
        q[0].x = a.x + nx; q[0].y = a.y + ny; q[1].x = b.x + nx; q[1].y = b.y + ny; q[2].x = b.x - nx; q[2].y = b.y - ny; q[3].x = a.x - nx; q[3].y = a.y - ny; poly(k->k, q, 4);
        if (!closed && k->cap == 2) { if (i == 0) disc(k->k, a, h); if (i == n - 2) disc(k->k, b, h); }
        if (closed || i < n - 2) {                           /* the corner at b */
            PD c = k->p[(i + 2) % n]; double ex = c.x - b.x, ey = c.y - b.y, m = sqrt(ex * ex + ey * ey), cr, co, s; if (m <= 0) continue; ex /= m; ey /= m; cr = dx * ey - dy * ex; co = dx * ex + dy * ey; if (fabs(cr) < 1e-6 && co > 0) continue; if (k->join == 2) { disc(k->k, b, h); continue; }
            s = cr > 0 ? -1 : 1; q[0] = b; q[1].x = b.x + s * nx; q[1].y = b.y + s * ny; q[3].x = b.x - s * ey * h; q[3].y = b.y + s * ex * h;
            if (k->join != 1 && 1 + co > 1e-9 && sqrt(2 / (1 + co)) <= k->miter) { q[2].x = b.x + s * (nx - ey * h) / (1 + co); q[2].y = b.y + s * (ny + ex * h) / (1 + co); poly(k->k, q, 4); } else { q[2] = q[3]; poly(k->k, q, 3); }
        }
    }
    k->n = 0;
}
static HRESULT WINAPI w_close(WK *k) { (void)k; return S_OK; }
static void *const V_WK[] = { (void *)w_qi, (void *)w_ref, (void *)w_ref, (void *)w_mode, (void *)w_mode, (void *)w_begin, (void *)w_lines, (void *)w_curves, (void *)w_end, (void *)w_close };
HRESULT rexsh_d2_widen(void *g, float width, void *style, const float *m, float tol, void *sink)
{
    CK k; WK w; ED *r; int n; HRESULT hr; if (!sink) return E_INVALIDARG; memset(&k, 0, sizeof k); memset(&w, 0, sizeof w); k.v = V_CK; k.mode[0] = 1; w.v = V_WK; w.k = &k; w.h = fabs(width) / 2; w.miter = 10;
    if (style) { w.cap = (int)((DWORD (WINAPI *)(void *))VT(style, 4))(style); w.miter = ((float (WINAPI *)(void *))VT(style, 7))(style); w.join = (int)((DWORD (WINAPI *)(void *))VT(style, 8))(style); }
    hr = ((HRESULT (WINAPI *)(void *, int, const float *, float, void *))VT(g, 9))(g, 1, NULL, tol > 0 ? tol : 0.25f, &w); drop(w.p); if (FAILED(hr) || k.bad) { drop(k.e); return FAILED(hr) ? hr : E_OUTOFMEMORY; }
    if (m) { int i; double det = (double)m[0] * m[3] - (double)m[1] * m[2]; (void)det; for (i = 0; i < k.n; i++) { PD a = k.e[i].a, b = k.e[i].b; k.e[i].a.x = a.x * m[0] + a.y * m[2] + m[4]; k.e[i].a.y = a.x * m[1] + a.y * m[3] + m[5]; k.e[i].b.x = b.x * m[0] + b.y * m[2] + m[4]; k.e[i].b.y = b.x * m[1] + b.y * m[3] + m[5]; } }
    r = pieces(&k, 0, &n); drop(k.e); if (!r) return E_OUTOFMEMORY; tell(r, n, sink); drop(r); return S_OK;
}
/* the four inner points of a patch that has only its twelve outer ones (Coons): documented by Microsoft as the usual formula */
REXAPI void WINAPI rex_D2D1GetGradientMeshInteriorPointsFromCoonsPatch(const P2 *p0, const P2 *p1, const P2 *p2, const P2 *p3, const P2 *p4, const P2 *p5, const P2 *p6, const P2 *p7, const P2 *p8, const P2 *p9, const P2 *p10, const P2 *p11, P2 *i11, P2 *i12, P2 *i21, P2 *i22)
{
#define IN4(o, f, a, b, c, d, e, g, h, j) o->f = (-4 * a->f + 6 * (b->f + c->f) - 2 * (d->f + e->f) + 3 * (g->f + h->f) - j->f) / 9
#define INNER(o, a, b, c, d, e, g, h, j) { IN4(o, x, a, b, c, d, e, g, h, j); IN4(o, y, a, b, c, d, e, g, h, j); }
    INNER(i11, p0, p1, p11, p3, p9, p8, p4, p6) INNER(i12, p3, p2, p4, p0, p6, p7, p11, p9) INNER(i21, p9, p10, p8, p0, p6, p1, p5, p3) INNER(i22, p6, p5, p7, p9, p3, p2, p10, p0)
}

/* ---- a Direct3D device and a surface as the Windows Runtime sees them --------------------------------- */
typedef struct { void *const *v; LONG ref; void *const *cl, *const *ac; IUnknown *in; int surf; } DX;
static const GUID G_UNK = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } }, G_INS = { 0xAF86E2E0, 0xB12D, 0x4C6A, { 0x9C, 0x5A, 0xD7, 0xAA, 0x65, 0x10, 0x1E, 0x90 } }, G_DEV = { 0xA37624AB, 0x8D5F, 0x4650, { 0x9D, 0x3E, 0x9E, 0xAE, 0x3D, 0x9B, 0xC6, 0x70 } },
    G_SUR = { 0x0BF4A146, 0x13C1, 0x4694, { 0xBE, 0xE3, 0x7A, 0xBF, 0x15, 0xEA, 0xF5, 0x86 } }, G_CLO = { 0x30D5A829, 0x7FA4, 0x4026, { 0x83, 0xBB, 0xD7, 0x5B, 0xAE, 0x4E, 0xA9, 0x9E } }, G_ACC = { 0xA9B3D012, 0x3DF2, 0x4EE3, { 0xB8, 0xD1, 0x86, 0x95, 0xF4, 0x57, 0xD3, 0xC1 } },
    G_DXDEV = { 0x54EC77FA, 0x1377, 0x44E6, { 0x8C, 0x32, 0x88, 0xFD, 0x5F, 0x44, 0xC8, 0x4C } }, G_DXSUR = { 0xCAFCB56C, 0x6AC3, 0x4889, { 0xBF, 0x47, 0x9E, 0x23, 0xBB, 0xD2, 0x60, 0xEC } };
#define EQ(a, b) (!memcmp(a, b, 16))
static HRESULT WINAPI x_qi(DX *d, const GUID *i, void **o)
{ if (!o) return E_POINTER; *o = NULL; if (EQ(i, &G_UNK) || EQ(i, &G_INS) || EQ(i, d->surf ? &G_SUR : &G_DEV)) *o = &d->v; else if (EQ(i, &G_CLO)) *o = &d->cl; else if (EQ(i, &G_ACC)) *o = &d->ac; else return E_NOINTERFACE; InterlockedIncrement(&d->ref); return S_OK; }
static ULONG WINAPI x_add(DX *d) { InterlockedIncrement(&d->ref); return (ULONG)d->ref; }
static ULONG WINAPI x_rel(DX *d) { LONG n = InterlockedDecrement(&d->ref); if (!n) { if (d->in) d->in->lpVtbl->Release(d->in); drop(d); return 0; } return n < 0 ? 0 : (ULONG)d->ref; }
static HRESULT WINAPI x_iids(DX *d, ULONG *n, GUID **g) { (void)d; if (n) *n = 0; if (g) *g = NULL; return S_OK; }
REXAPI HRESULT WINAPI rex_WindowsCreateString(const WCHAR *s, UINT n, void **o);
static HRESULT WINAPI x_name(DX *d, void **o) { static const WCHAR A[] = { 'W', 'i', 'n', 'd', 'o', 'w', 's', '.', 'G', 'r', 'a', 'p', 'h', 'i', 'c', 's', '.', 'D', 'i', 'r', 'e', 'c', 't', 'X', '.', 'D', 'i', 'r', 'e', 'c', 't', '3', 'D', '1', '1', '.', 'D', 'i', 'r', 'e', 'c', 't', '3', 'D' }; WCHAR b[60]; memcpy(b, A, sizeof A); { static const char D[] = "Device", S[] = "Surface"; const char *q = d->surf ? S : D; int n = (int)(sizeof A / 2); while (*q) b[n++] = (WCHAR)*q++; return rex_WindowsCreateString(b, (UINT)n, o); } }
static HRESULT WINAPI x_trust(DX *d, int *o) { (void)d; if (!o) return E_POINTER; *o = 0; return S_OK; }
static HRESULT WINAPI x_trim(DX *d) { (void)d; return S_OK; }                      /* (nothing is kept only for speed) */
static HRESULT WINAPI x_desc(DX *d, int *o)                  /* width, height, format, multisample count and quality: as DXGI_SURFACE_DESC */
{ if (!o) return E_POINTER; if (!d->in) return ((HRESULT)0x80000013L); return ((HRESULT (WINAPI *)(void *, void *))VT(d->in, 8))(d->in, o); }
#define OF(p, f) ((DX *)((BYTE *)(p) - (DWORD)&((DX *)0)->f))
static HRESULT WINAPI y_qi(void *p, const GUID *i, void **o) { return x_qi(OF(p, cl), i, o); } static ULONG WINAPI y_add(void *p) { return x_add(OF(p, cl)); } static ULONG WINAPI y_rel(void *p) { return x_rel(OF(p, cl)); }
static HRESULT WINAPI y_iids(void *p, ULONG *n, GUID **g) { return x_iids(OF(p, cl), n, g); } static HRESULT WINAPI y_name(void *p, void **o) { return x_name(OF(p, cl), o); } static HRESULT WINAPI y_trust(void *p, int *o) { return x_trust(OF(p, cl), o); }
static HRESULT WINAPI y_close(void *p) { DX *d = OF(p, cl); IUnknown *u = d->in; d->in = NULL; if (u) u->lpVtbl->Release(u); return S_OK; }
static HRESULT WINAPI z_qi(void *p, const GUID *i, void **o) { return x_qi(OF(p, ac), i, o); } static ULONG WINAPI z_add(void *p) { return x_add(OF(p, ac)); } static ULONG WINAPI z_rel(void *p) { return x_rel(OF(p, ac)); }
static HRESULT WINAPI z_get(void *p, const GUID *i, void **o) { DX *d = OF(p, ac); if (!o) return E_POINTER; *o = NULL; if (!d->in) return ((HRESULT)0x80000013L); return d->in->lpVtbl->QueryInterface(d->in, i, o); }
static void *const V_DEV[] = { (void *)x_qi, (void *)x_add, (void *)x_rel, (void *)x_iids, (void *)x_name, (void *)x_trust, (void *)x_trim };
static void *const V_SUR[] = { (void *)x_qi, (void *)x_add, (void *)x_rel, (void *)x_iids, (void *)x_name, (void *)x_trust, (void *)x_desc };
static void *const V_CLO[] = { (void *)y_qi, (void *)y_add, (void *)y_rel, (void *)y_iids, (void *)y_name, (void *)y_trust, (void *)y_close };
static void *const V_ACC[] = { (void *)z_qi, (void *)z_add, (void *)z_rel, (void *)z_get };
static HRESULT made(IUnknown *in, const GUID *need, int surf, void **o)
{ void *q; DX *d; if (!o) return E_POINTER; *o = NULL; if (!in) return E_INVALIDARG; if (FAILED(in->lpVtbl->QueryInterface(in, (REFIID)need, &q))) return E_NOINTERFACE; if ((d = (DX *)get(sizeof *d)) == NULL) { ((IUnknown *)q)->lpVtbl->Release((IUnknown *)q); return E_OUTOFMEMORY; } d->v = surf ? V_SUR : V_DEV; d->cl = V_CLO; d->ac = V_ACC; d->ref = 1; d->in = (IUnknown *)q; d->surf = surf; *o = d; return S_OK; }
REXAPI HRESULT WINAPI rex_CreateDirect3D11DeviceFromDXGIDevice(IUnknown *in, void **o) { return made(in, &G_DXDEV, 0, o); }
REXAPI HRESULT WINAPI rex_CreateDirect3D11SurfaceFromDXGISurface(IUnknown *in, void **o) { return made(in, &G_DXSUR, 1, o); }
