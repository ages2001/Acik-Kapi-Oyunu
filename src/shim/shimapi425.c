/*
 * shimapi425.c - RetroExtender shim, batch 425: the geometries of Direct2D
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * D2D1CreateFactory gives a factory that makes geometries: paths, rectangles,
 * ellipses, groups, transformed ones.  They keep what they are given and can
 * be read out again (Stream, Simplify, GetBounds), which is all a program
 * needs that hands them on to somebody who draws them: the pictures of the
 * WinUI controls and everything the Lottie generator writes for
 * Windows.UI.Composition do so.  There is no surface to draw on here: the
 * render targets answer "not implemented", as D2D1CreateFactory did as a
 * whole before.
 */
#include <windows.h>
#include <string.h>
#include <math.h>
#include "rex.h"
#include "shimhost.h"

#ifndef REXAPI
#define REXAPI
#endif
#define E_NOTIMPL_ ((HRESULT)0x80004001L)
#define E_WRONGSTATE ((HRESULT)0x88990001L)                  /* D2DERR_WRONG_STATE */
typedef struct { float x, y; } P2;
typedef struct { float m[6]; } M32;
/* what a point is: 0 a line's end, 1 a point of a Bezier curve (three of them), 2 the start of a figure (hollow: + 16), 8 the last of a figure that is closed */
typedef struct FG { void *const *v; LONG ref; struct FF *f; int kind; int open; int n, cap; P2 *p; BYTE *t; int mode; int figs, segs; float own[6]; struct SK *sink; } FG;
typedef struct FF { void *const *v; LONG ref; } FF;
typedef struct SK { void *const *v; LONG ref; FG *g; int in; } SK;
typedef struct { void *const *v; LONG ref; FF *f; DWORD d[8]; int n; float *dash; } SS;
static const DWORD I_TAIL[3] = { 0x11DC12E2, 0x1100ED9F, 0xF955A043 };       /* {2CD906xx-12E2-11DC-9FED-001143A055F9} */
static const GUID I_UNK = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID I_FAC = { 0x06152247, 0x6F50, 0x465A, { 0x92, 0x45, 0x11, 0x8B, 0xFD, 0x3B, 0x60, 0x07 } };
static const GUID I_FAC1 = { 0xBB12D362, 0xDAEE, 0x4B9A, { 0xAA, 0x1D, 0x14, 0xBA, 0x40, 0x1C, 0xFA, 0x1F } }, I_FAC2 = { 0x94F81A73, 0x9212, 0x4376, { 0x9C, 0x58, 0xB1, 0x6A, 0x3A, 0x0D, 0x39, 0x92 } },
    I_PATH1 = { 0x62BAA2D2, 0xAB54, 0x41B7, { 0xB8, 0x72, 0x78, 0x7E, 0x01, 0x06, 0xA4, 0x21 } }, I_SS1 = { 0x10A72A66, 0xE91C, 0x43F4, { 0x99, 0x3F, 0xDD, 0xF4, 0xB8, 0x2B, 0x0B, 0x4A } };
HRESULT rexsh_d2_combine(void *g, void *h, int op, const float *mh, float tol, void *sink); HRESULT rexsh_d2_outline(void *g, const float *m, float tol, void *sink); HRESULT rexsh_d2_compare(void *g, void *h, const float *mh, float tol, int *rel); HRESULT rexsh_d2_triangles(void *g, const float *m, float tol, void *sink); HRESULT rexsh_d2_widen(void *g, float width, void *style, const float *m, float tol, void *sink);          /* shimapi520.c */
static int d2id(const GUID *g, int lo) { return g->Data1 == 0x2CD90600UL + (DWORD)lo && !memcmp(&g->Data2, I_TAIL, 12); }
#define EQ(a, b) (!memcmp(a, b, 16))
static void *mem(DWORD n) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n); }
static void mfree(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static int room(FG *g, int more)
{
    if (g->n + more > g->cap) {
        int c = g->cap * 2 + more + 32; P2 *p = (P2 *)mem(c * sizeof(P2)); BYTE *t = (BYTE *)mem(c); if (!p || !t) { mfree(p); mfree(t); return 0; }
        if (g->n) { memcpy(p, g->p, g->n * sizeof(P2)); memcpy(t, g->t, g->n); }
        mfree(g->p); mfree(g->t); g->p = p; g->t = t; g->cap = c;
    }
    return 1;
}
static void add(FG *g, double x, double y, int t) { if (!room(g, 1)) return; g->p[g->n].x = (float)x; g->p[g->n].y = (float)y; g->t[g->n++] = (BYTE)t; if ((t & 7) == 2) g->figs++; else if ((t & 7) == 0) g->segs++; }
static void curve(FG *g, double a, double b, double c, double d, double x, double y) { add(g, a, b, 1); add(g, c, d, 1); add(g, x, y, 1); g->segs++; }
static void arc(FG *g, double x, double y, double rx, double ry, double deg, int sweep, int large)       /* from the last point; as in SVG 1.1, F.6 */
{
    double x0, y0, r = deg * 0.017453292519943295, c = cos(r), s = sin(r), dx, dy, a, b, q, cx, cy, ux, uy, t0, dt; int n, i, k, seg = g->segs; if (!g->n) return;
    x0 = g->p[g->n - 1].x; y0 = g->p[g->n - 1].y; dx = (x0 - x) / 2; dy = (y0 - y) / 2; rx = fabs(rx); ry = fabs(ry); if (rx < 1e-6 || ry < 1e-6) { add(g, x, y, 0); return; }
    a = c * dx + s * dy; b = -s * dx + c * dy; q = a * a / (rx * rx) + b * b / (ry * ry); if (q > 1) { q = sqrt(q); rx *= q; ry *= q; }
    q = (rx * rx * ry * ry - rx * rx * b * b - ry * ry * a * a) / (rx * rx * b * b + ry * ry * a * a + 1e-30); q = q > 0 ? sqrt(q) : 0; if (large == sweep) q = -q;
    ux = q * rx * b / ry; uy = -q * ry * a / rx; cx = c * ux - s * uy + (x0 + x) / 2; cy = s * ux + c * uy + (y0 + y) / 2;
    t0 = atan2((b - uy) / ry, (a - ux) / rx); dt = atan2((-b - uy) / ry, (-a - ux) / rx) - t0; if (sweep && dt < 0) dt += 6.283185307179586; else if (!sweep && dt > 0) dt -= 6.283185307179586;
    n = (int)(fabs(dt) / 1.5707964) + 1; dt /= n; q = 4.0 / 3.0 * tan(dt / 4);
    for (i = 0; i < n; i++, t0 += dt) {
        double c0 = cos(t0), s0 = sin(t0), c1 = cos(t0 + dt), s1 = sin(t0 + dt), z[3][2];
        z[0][0] = c0 - q * s0; z[0][1] = s0 + q * c0; z[1][0] = c1 + q * s1; z[1][1] = s1 - q * c1; z[2][0] = c1; z[2][1] = s1;
        for (k = 0; k < 3; k++) { double mx = z[k][0] * rx, my = z[k][1] * ry; if (i == n - 1 && k == 2) add(g, x, y, 1); else add(g, c * mx - s * my + cx, s * mx + c * my + cy, 1); }
    }
    g->segs = seg + 1;
}
static void shut(FG *g) { if (g->n) g->t[g->n - 1] |= 8; }

/* ---- geometries -------------------------------------------------------------------------------- */
static ULONG WINAPI f_add(FF *t) { return (ULONG)InterlockedIncrement(&t->ref) ? (ULONG)t->ref : 0; }
static ULONG WINAPI f_rel(FF *t) { LONG n = InterlockedDecrement(&t->ref); if (!n) { mfree(t); return 0; } return n < 0 ? 0 : (ULONG)t->ref; }
static HRESULT WINAPI g_qi(FG *g, const GUID *i, void **o)
{
    static const BYTE K[] = { 0xA5, 0xA2, 0xA3, 0xA4, 0xA6, 0xBB }; if (!o) return E_POINTER;
    if (EQ(i, &I_UNK) || d2id(i, 0x91) || d2id(i, 0xA1) || d2id(i, K[g->kind]) || (g->kind == 0 && EQ(i, &I_PATH1))) { InterlockedIncrement(&g->ref); *o = g; return S_OK; } *o = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI g_add(FG *g) { InterlockedIncrement(&g->ref); return (ULONG)g->ref; }
static ULONG WINAPI g_rel(FG *g) { LONG n = InterlockedDecrement(&g->ref); if (n == 0) { f_rel(g->f); mfree(g->p); mfree(g->t); mfree(g); return 0; } return n < 0 ? 0 : (ULONG)g->ref; }
static void WINAPI g_fac(FG *g, void **o) { f_add(g->f); *o = g->f; }
static P2 at(const P2 *p, const float *m) { P2 q; if (!m) return *p; q.x = p->x * m[0] + p->y * m[2] + m[4]; q.y = p->x * m[1] + p->y * m[3] + m[5]; return q; }
#define SV(s, n) (((void **)*(void **)(s))[n])
static void flat(const P2 *a, const P2 *b, const P2 *c, const P2 *d, float tol, void *sink)       /* a curve as lines */
{
    double l = fabs(b->x - a->x) + fabs(b->y - a->y) + fabs(c->x - b->x) + fabs(c->y - b->y) + fabs(d->x - c->x) + fabs(d->y - c->y); int n = (int)(sqrt(l / (tol > 0.001f ? tol : 0.25f)) * 0.8) + 2, i; if (n > 64) n = 64;
    for (i = 1; i <= n; i++) { double t = (double)i / n, u = 1 - t; P2 q; q.x = (float)(u * u * u * a->x + 3 * u * u * t * b->x + 3 * u * t * t * c->x + t * t * t * d->x); q.y = (float)(u * u * u * a->y + 3 * u * u * t * b->y + 3 * u * t * t * c->y + t * t * t * d->y); if (i == n) q = *d; ((void (WINAPI *)(void *, const P2 *, UINT))SV(sink, 6))(sink, &q, 1); }
}
static HRESULT pour(FG *g, const float *m, int lines, float tol, void *sink)
{
    int i, open = 0; if (!sink) return E_INVALIDARG; if (g->kind == 0 && g->open != 2) return E_WRONGSTATE;
    ((void (WINAPI *)(void *, int))SV(sink, 3))(sink, g->mode);
    for (i = 0; i < g->n; i++) {
        P2 q = at(&g->p[i], m); int k = g->t[i];
        if ((k & 7) == 2) { if (open) ((void (WINAPI *)(void *, int))SV(sink, 8))(sink, 0); ((void (WINAPI *)(void *, float, float, int))SV(sink, 5))(sink, q.x, q.y, k & 16 ? 1 : 0); open = 1; }
        else if ((k & 7) == 0) ((void (WINAPI *)(void *, const P2 *, UINT))SV(sink, 6))(sink, &q, 1);
        else if (i + 2 < g->n) { P2 z[3]; z[0] = q; z[1] = at(&g->p[i + 1], m); z[2] = at(&g->p[i + 2], m); if (lines) { P2 a = at(&g->p[i - 1], m); flat(&a, &z[0], &z[1], &z[2], tol, sink); } else ((void (WINAPI *)(void *, const P2 *, UINT))SV(sink, 7))(sink, z, 1); i += 2; k = g->t[i]; }
        if (k & 8 && open) { ((void (WINAPI *)(void *, int))SV(sink, 8))(sink, 1); open = 0; }
    }
    if (open) ((void (WINAPI *)(void *, int))SV(sink, 8))(sink, 0);
    return S_OK;
}
static HRESULT WINAPI g_simple(FG *g, int how, const float *m, float tol, void *sink) { return pour(g, m, how == 1, tol, sink); }
static HRESULT WINAPI g_stream(FG *g, void *sink) { return pour(g, NULL, 0, 0, sink); }
static HRESULT WINAPI g_bounds(FG *g, const float *m, float *r)
{
    int i, any = 0; if (!r) return E_INVALIDARG; if (g->kind == 0 && g->open != 2) return E_WRONGSTATE; r[0] = r[1] = 1e30f; r[2] = r[3] = -1e30f;
#define IN(q) { if (q.x < r[0]) r[0] = q.x; if (q.y < r[1]) r[1] = q.y; if (q.x > r[2]) r[2] = q.x; if (q.y > r[3]) r[3] = q.y; any = 1; }
    for (i = 0; i < g->n; i++) { P2 q; if ((g->t[i] & 7) != 1) { q = at(&g->p[i], m); IN(q) } else { P2 a = at(&g->p[i - 1], m), b = at(&g->p[i], m), c = at(&g->p[i + 1], m), d = at(&g->p[i + 2], m); int k; for (k = 1; k <= 32; k++) { double t = k / 32.0, u = 1 - t; q.x = (float)(u * u * u * a.x + 3 * u * u * t * b.x + 3 * u * t * t * c.x + t * t * t * d.x); q.y = (float)(u * u * u * a.y + 3 * u * u * t * b.y + 3 * u * t * t * c.y + t * t * t * d.y); IN(q) } i += 2; } }
    if (!any) { r[0] = r[1] = 1; r[2] = r[3] = 0; } return S_OK;
}
typedef struct { void *const *v; double x, y, area, len; P2 a, s; int in, wind, mode; } AK;  /* a sink that measures: area, length, the point inside or not */
static HRESULT WINAPI a_qi(AK *k, const GUID *i, void **o) { (void)i; *o = k; return S_OK; }
static ULONG WINAPI a_ref(AK *k) { (void)k; return 1; }
static void WINAPI a_mode(AK *k, int m) { k->mode = m; }
static void WINAPI a_flags(AK *k, int f) { (void)k; (void)f; }
static void WINAPI a_begin(AK *k, float x, float y, int how) { (void)how; k->a.x = k->s.x = x; k->a.y = k->s.y = y; }
static void side(AK *k, const P2 *b, int line)
{
    double dx = b->x - k->a.x, dy = b->y - k->a.y; if (line) k->len += sqrt(dx * dx + dy * dy); k->area += ((double)k->a.x * b->y - (double)b->x * k->a.y) / 2;
    if ((k->a.y > k->y) != (b->y > k->y) && k->x < dx * (k->y - k->a.y) / dy + k->a.x) { k->in = !k->in; k->wind += dy > 0 ? 1 : -1; } k->a = *b;
}
static void WINAPI a_lines(AK *k, const P2 *p, UINT n) { while (n--) side(k, p++, 1); }
static void WINAPI a_curves(AK *k, const P2 *p, UINT n) { while (n--) { side(k, p + 2, 1); p += 3; } }
static void WINAPI a_end(AK *k, int shutit) { side(k, &k->s, shutit); }
static HRESULT WINAPI a_close(AK *k) { (void)k; return S_OK; }
static void *const V_AK[] = { (void *)a_qi, (void *)a_ref, (void *)a_ref, (void *)a_mode, (void *)a_flags, (void *)a_begin, (void *)a_lines, (void *)a_curves, (void *)a_end, (void *)a_close };
static HRESULT measure(FG *g, const float *m, float tol, AK *k) { memset(k, 0, sizeof *k); k->v = V_AK; return pour(g, m, 1, tol, k); }
static HRESULT WINAPI g_inside(FG *g, float x, float y, const float *m, float tol, BOOL *in) { AK k; HRESULT hr; if (!in) return E_INVALIDARG; memset(&k, 0, sizeof k); k.v = V_AK; k.x = x; k.y = y; hr = pour(g, m, 1, tol, &k); *in = k.mode ? k.wind != 0 : k.in; return hr; }
static HRESULT WINAPI g_area(FG *g, const float *m, float tol, float *r) { AK k; HRESULT hr = measure(g, m, tol, &k); if (!r) return E_INVALIDARG; *r = (float)fabs(k.area); return hr; }
static HRESULT WINAPI g_len(FG *g, const float *m, float tol, float *r) { AK k; HRESULT hr = measure(g, m, tol, &k); if (!r) return E_INVALIDARG; *r = (float)k.len; return hr; }
static HRESULT WINAPI g_nw(FG *g, float w, void *st, const float *m, float tol, float *r)        /* GetWidenedBounds: a line's half on each side */
{ HRESULT hr; (void)st; (void)tol; hr = g_bounds(g, m, r); if (SUCCEEDED(hr) && r[2] >= r[0]) { float h = w / 2; if (m) h *= (float)(fabs(m[0]) + fabs(m[1]) > fabs(m[2]) + fabs(m[3]) ? sqrt(m[0] * m[0] + m[1] * m[1]) : sqrt(m[2] * m[2] + m[3] * m[3])); r[0] -= h; r[1] -= h; r[2] += h; r[3] += h; } return hr; }
static HRESULT WINAPI g_no8(FG *g, float a, float b, float c, void *d, const float *e, float f, BOOL *r) { (void)g; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; if (r) *r = 0; return E_NOTIMPL_; }
static HRESULT WINAPI g_comp(FG *g, void *a, const float *b, float c, int *d) { return rexsh_d2_compare(g, a, b, c, d); }
static HRESULT WINAPI g_tess(FG *g, const float *b, float c, void *d) { return rexsh_d2_triangles(g, b, c, d); }
static HRESULT WINAPI g_outl(FG *g, const float *b, float c, void *d) { return rexsh_d2_outline(g, b, c, d); }
static HRESULT WINAPI g_comb(FG *g, void *a, int b, const float *c, float d, void *e) { return rexsh_d2_combine(g, a, b, c, d, e); }
static HRESULT WINAPI g_wide(FG *g, float a, void *st, const float *b, float c, void *d) { return rexsh_d2_widen(g, a, st, b, c, d); }
/* the ways to write a path */
static HRESULT WINAPI k_qi(SK *k, const GUID *i, void **o) { if (!o) return E_POINTER; if (EQ(i, &I_UNK) || d2id(i, 0x9E) || d2id(i, 0x9F)) { InterlockedIncrement(&k->ref); *o = k; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI k_add(SK *k) { InterlockedIncrement(&k->ref); return (ULONG)k->ref; }
static ULONG WINAPI k_rel(SK *k) { LONG n = InterlockedDecrement(&k->ref); if (n == 0) { g_rel(k->g); mfree(k); return 0; } return n < 0 ? 0 : (ULONG)k->ref; }
static void WINAPI k_mode(SK *k, int m) { k->g->mode = m; }
static void WINAPI k_flags(SK *k, int f) { (void)k; (void)f; }
static void WINAPI k_begin(SK *k, float x, float y, int how) { add(k->g, x, y, how ? 18 : 2); k->in = 1; }
static void WINAPI k_lines(SK *k, const P2 *p, UINT n) { while (n--) { add(k->g, p->x, p->y, 0); p++; } }
static void WINAPI k_curves(SK *k, const P2 *p, UINT n) { while (n--) { curve(k->g, p[0].x, p[0].y, p[1].x, p[1].y, p[2].x, p[2].y); p += 3; } }
static void WINAPI k_end(SK *k, int how) { if (how) shut(k->g); k->in = 0; }
static HRESULT WINAPI k_close(SK *k) { if (k->g->open != 1 || k->in) return E_WRONGSTATE; k->g->open = 2; return S_OK; }
static void WINAPI k_line(SK *k, float x, float y) { add(k->g, x, y, 0); }
static void WINAPI k_curve(SK *k, const P2 *p) { k_curves(k, p, 1); }
static void WINAPI k_quads(SK *k, const P2 *p, UINT n) { while (n--) { P2 a; if (!k->g->n) return; a = k->g->p[k->g->n - 1]; curve(k->g, a.x + (p[0].x - a.x) * 2 / 3, a.y + (p[0].y - a.y) * 2 / 3, p[1].x + (p[0].x - p[1].x) * 2 / 3, p[1].y + (p[0].y - p[1].y) * 2 / 3, p[1].x, p[1].y); p += 2; } }
static void WINAPI k_quad(SK *k, const P2 *p) { k_quads(k, p, 1); }
static void WINAPI k_arc(SK *k, const DWORD *s) { const float *f = (const float *)s; arc(k->g, f[0], f[1], f[2], f[3], f[4], (int)s[5], (int)s[6]); }
static void *const V_SK[] = { (void *)k_qi, (void *)k_add, (void *)k_rel, (void *)k_mode, (void *)k_flags, (void *)k_begin, (void *)k_lines, (void *)k_curves, (void *)k_end, (void *)k_close, (void *)k_line, (void *)k_curve, (void *)k_quad, (void *)k_quads, (void *)k_arc };
static HRESULT WINAPI g_open(FG *g, void **o)
{ SK *k; if (!o) return E_INVALIDARG; *o = NULL; if (g->open) return E_WRONGSTATE; if ((k = (SK *)mem(sizeof *k)) == NULL) return E_OUTOFMEMORY; k->v = V_SK; k->ref = 1; k->g = g; g_add(g); g->open = 1; *o = k; return S_OK; }
static HRESULT WINAPI g_segs(FG *g, UINT *n) { if (!n) return E_INVALIDARG; if (g->open != 2) return E_WRONGSTATE; *n = (UINT)g->segs; return S_OK; }
static HRESULT WINAPI g_figs(FG *g, UINT *n) { if (!n) return E_INVALIDARG; if (g->open != 2) return E_WRONGSTATE; *n = (UINT)g->figs; return S_OK; }
static void WINAPI g_own4(FG *g, float *r) { memcpy(r, g->own, g->kind == 1 || g->kind == 3 ? 16 : 24); }
static int WINAPI g_zero(FG *g) { return g->mode; }          /* (GetFillMode of a group) */
static UINT WINAPI g_cnt(FG *g) { (void)g; return 0; }
static void WINAPI g_srcs(FG *g, void **o, UINT n) { (void)g; while (n--) *o++ = NULL; }
#define GEOMETRY (void *)g_qi, (void *)g_add, (void *)g_rel, (void *)g_fac, (void *)g_bounds, (void *)g_nw, (void *)g_no8, (void *)g_inside, (void *)g_comp, (void *)g_simple, (void *)g_tess, (void *)g_comb, (void *)g_outl, (void *)g_area, (void *)g_len, (void *)g_atlen, (void *)g_wide
/* ID2D1PathGeometry1::ComputePointAndSegmentAtLength; and ComputePointAtLength, for every geometry */
typedef struct { void *const *v; double left; P2 at, st, p, t; int seg, fig, found, cnt; } LK;
static void lk(LK *k, const P2 *b) { double dx = b->x - k->at.x, dy = b->y - k->at.y, l = sqrt(dx * dx + dy * dy); if (!k->found && l > 0) { k->t.x = (float)(dx / l); k->t.y = (float)(dy / l); if (l >= k->left) { k->p.x = (float)(k->at.x + dx * k->left / l); k->p.y = (float)(k->at.y + dy * k->left / l); k->found = 1; } else { k->left -= l; k->p = *b; } } k->at = *b; }
static void WINAPI l_begin(LK *k, float x, float y, int how) { (void)how; k->at.x = k->st.x = x; k->at.y = k->st.y = y; if (!k->found) { if (k->cnt++) k->fig++; k->p = k->at; } }
static void WINAPI l_lines(LK *k, const P2 *p, UINT n) { while (n--) lk(k, p++); }
static void WINAPI l_curves(LK *k, const P2 *p, UINT n) { while (n--) { lk(k, p + 2); p += 3; } }
static void WINAPI l_end(LK *k, int how) { if (how) { P2 s = k->st; lk(k, &s); } }
static void *const V_LK[] = { (void *)a_qi, (void *)a_ref, (void *)a_ref, (void *)a_flags, (void *)a_flags, (void *)l_begin, (void *)l_lines, (void *)l_curves, (void *)l_end, (void *)a_close };
static HRESULT along(FG *g, float a, const float *m, float tol, LK *k) { memset(k, 0, sizeof *k); k->v = V_LK; k->left = a > 0 ? a : 0; return pour(g, m, 1, tol, k); }
static HRESULT WINAPI g_atlen(FG *g, float a, const float *m, float tol, P2 *p, P2 *t) { LK k; HRESULT hr = along(g, a, m, tol, &k); if (FAILED(hr)) return hr; if (p) *p = k.p; if (t) *t = k.t; return S_OK; }
static HRESULT WINAPI g_atseg(FG *g, float a, UINT from, const float *m, float tol, DWORD *o)          /* point, tangent, segment, figure, length to the segment's end */
{
    LK k; HRESULT hr; int i; double w = 0, was; if (!o) return E_INVALIDARG; if (from) return E_NOTIMPL_; hr = along(g, a, m, tol, &k); if (FAILED(hr)) return hr; memcpy(o, &k.p, 8); memcpy(o + 2, &k.t, 8); o[4] = 0; o[5] = (DWORD)k.fig; *(float *)&o[6] = 0;
    { FG h; int n = 0; h = *g; h.kind = 1; for (i = 0; i < g->n; i++) { AK z; int c = g->t[i] & 7; if (c == 2) continue; if (c == 1) i += 2; h.n = i + 1; was = w; if (FAILED(measure(&h, m, tol, &z))) break; w = z.len; if (w >= a - 1e-4 || i >= g->n - 1) { o[4] = (DWORD)n; *(float *)&o[6] = (float)(w - was); break; } n++; } } return S_OK;
}
static void *const V_PATH[] = { GEOMETRY, (void *)g_open, (void *)g_stream, (void *)g_segs, (void *)g_figs, (void *)g_atseg };
static void *const V_OWN[] = { GEOMETRY, (void *)g_own4 };
static void *const V_GROUP[] = { GEOMETRY, (void *)g_zero, (void *)g_cnt, (void *)g_srcs };
static FG *make(FF *f, int kind, void *const *v) { FG *g = (FG *)mem(sizeof *g); if (!g) return NULL; g->v = v; g->ref = 1; g->f = f; f_add(f); g->kind = kind; g->open = kind ? 2 : 0; return g; }

/* ---- the factory ---------------------------------------------------------------------------------- */
static HRESULT WINAPI f_qi(FF *f, const GUID *i, void **o) { if (!o) return E_POINTER; if (EQ(i, &I_UNK) || EQ(i, &I_FAC) || EQ(i, &I_FAC1) || EQ(i, &I_FAC2)) { f_add(f); *o = f; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static HRESULT WINAPI f_metrics(FF *f) { (void)f; return S_OK; }
static void WINAPI f_dpi(FF *f, float *x, float *y) { HDC dc = GetDC(NULL); (void)f; *x = (float)GetDeviceCaps(dc, LOGPIXELSX); *y = (float)GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(NULL, dc); }
#define NEWG(kind, v) FG *g; if (!o || !r) return E_INVALIDARG; *o = NULL; if ((g = make(f, kind, v)) == NULL) return E_OUTOFMEMORY; *o = g
static HRESULT WINAPI f_rect(FF *f, const float *r, void **o) { NEWG(1, V_OWN); memcpy(g->own, r, 16); add(g, r[0], r[1], 2); add(g, r[2], r[1], 0); add(g, r[2], r[3], 0); add(g, r[0], r[3], 0); shut(g); return S_OK; }
static HRESULT WINAPI f_round(FF *f, const float *r, void **o)
{ float a, b; NEWG(2, V_OWN); memcpy(g->own, r, 24); a = r[4]; b = r[5]; if (a > (r[2] - r[0]) / 2) a = (r[2] - r[0]) / 2; if (b > (r[3] - r[1]) / 2) b = (r[3] - r[1]) / 2;
  add(g, r[0] + a, r[1], 2); add(g, r[2] - a, r[1], 0); arc(g, r[2], r[1] + b, a, b, 0, 1, 0); add(g, r[2], r[3] - b, 0); arc(g, r[2] - a, r[3], a, b, 0, 1, 0); add(g, r[0] + a, r[3], 0); arc(g, r[0], r[3] - b, a, b, 0, 1, 0); add(g, r[0], r[1] + b, 0); arc(g, r[0] + a, r[1], a, b, 0, 1, 0); shut(g); return S_OK; }
static HRESULT WINAPI f_ell(FF *f, const float *r, void **o)
{ NEWG(3, V_OWN); memcpy(g->own, r, 16); add(g, r[0] - r[2], r[1], 2); arc(g, r[0] + r[2], r[1], r[2], r[3], 0, 1, 0); arc(g, r[0] - r[2], r[1], r[2], r[3], 0, 1, 0); shut(g); return S_OK; }
static int join(FG *g, void *src, const float *m)            /* another geometry's lines into this one */
{ SK k; memset(&k, 0, sizeof k); k.v = V_SK; k.ref = 100; k.g = g; { int mode = g->mode; HRESULT hr = ((HRESULT (WINAPI *)(void *, int, const float *, float, void *))SV(src, 9))(src, 0, m, 0.25f, &k); g->mode = mode; return SUCCEEDED(hr); } }
static HRESULT WINAPI f_group(FF *f, int mode, void **r, UINT n, void **o) { UINT i; NEWG(4, V_GROUP); g->mode = mode; for (i = 0; i < n; i++) if (!r[i] || !join(g, r[i], NULL)) { g_rel(g); *o = NULL; return E_INVALIDARG; } return S_OK; }
static HRESULT WINAPI f_tran(FF *f, void *r, const float *m, void **o)
{ NEWG(5, V_OWN); if (!m || !join(g, r, m)) { g_rel(g); *o = NULL; return E_INVALIDARG; } memcpy(g->own, m, 24); return S_OK; }
static HRESULT WINAPI f_path(FF *f, void **o) { FG *g; if (!o) return E_INVALIDARG; *o = g = make(f, 0, V_PATH); return g ? S_OK : E_OUTOFMEMORY; }
/* a stroke style: only what it was given */
static HRESULT WINAPI s_qi(SS *s, const GUID *i, void **o) { if (!o) return E_POINTER; if (EQ(i, &I_UNK) || d2id(i, 0x91) || d2id(i, 0x9D) || EQ(i, &I_SS1)) { InterlockedIncrement(&s->ref); *o = s; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI s_add(SS *s) { InterlockedIncrement(&s->ref); return (ULONG)s->ref; }
static ULONG WINAPI s_rel(SS *s) { LONG n = InterlockedDecrement(&s->ref); if (n == 0) { f_rel(s->f); mfree(s->dash); mfree(s); return 0; } return n < 0 ? 0 : (ULONG)s->ref; }
static void WINAPI s_fac(SS *s, void **o) { f_add(s->f); *o = s->f; }
static DWORD WINAPI s_0(SS *s) { return s->d[0]; } static DWORD WINAPI s_1(SS *s) { return s->d[1]; } static DWORD WINAPI s_2(SS *s) { return s->d[2]; } static DWORD WINAPI s_3(SS *s) { return s->d[3]; } static DWORD WINAPI s_5(SS *s) { return s->d[5]; }
static float WINAPI s_4(SS *s) { return *(float *)&s->d[4]; } static float WINAPI s_6(SS *s) { return *(float *)&s->d[6]; }
static UINT WINAPI s_n(SS *s) { return (UINT)s->n; }
static void WINAPI s_dash(SS *s, float *d, UINT n) { UINT i; for (i = 0; i < n; i++) d[i] = i < (UINT)s->n ? s->dash[i] : 0; }
static DWORD WINAPI s_7(SS *s) { return s->d[7]; }
static void *const V_SS[] = { (void *)s_qi, (void *)s_add, (void *)s_rel, (void *)s_fac, (void *)s_0, (void *)s_1, (void *)s_2, (void *)s_4, (void *)s_3, (void *)s_6, (void *)s_5, (void *)s_n, (void *)s_dash, (void *)s_7 };
static HRESULT WINAPI f_stroke(FF *f, const DWORD *r, const float *dash, UINT n, void **o)      /* startCap, endCap, dashCap, lineJoin, miterLimit, dashStyle, dashOffset */
{ SS *s; if (!o || !r) return E_INVALIDARG; *o = NULL; if ((s = (SS *)mem(sizeof *s)) == NULL) return E_OUTOFMEMORY; s->v = V_SS; s->ref = 1; s->f = f; f_add(f); memcpy(s->d, r, 28); if (n && dash && (s->dash = (float *)mem(n * 4)) != NULL) { memcpy(s->dash, dash, n * 4); s->n = (int)n; } *o = s; return S_OK; }
static HRESULT WINAPI f_stroke1(FF *f, const DWORD *r, const float *dash, UINT n, void **o) { HRESULT hr = f_stroke(f, r, dash, n, o); if (SUCCEEDED(hr)) ((SS *)*o)->d[7] = r[7]; return hr; }
static HRESULT WINAPI f_no3(FF *f, void *a, void *b, void **o) { (void)f; (void)a; (void)b; if (o) *o = NULL; return E_NOTIMPL_; }
HRESULT rexsh_d2_block(void *fac, const void *d, void *trp, void **out); HRESULT rexsh_d2_hwnd(void *fac, const void *prop, const DWORD *hp, void **o); HRESULT rexsh_d2_dc(void *fac, const void *prop, void **o);        /* shimapi428.c */
static HRESULT WINAPI f_block(FF *f, void *d, void *t, void **o) { return rexsh_d2_block(f, d, t, o); }
static HRESULT WINAPI f_hwnd(FF *f, void *p, void *h, void **o) { return rexsh_d2_hwnd(f, p, (const DWORD *)h, o); }
static HRESULT WINAPI f_dc(FF *f, void *p, void **o) { return rexsh_d2_dc(f, p, o); }
HRESULT rexsh_d2_dxgi(void *fac, IUnknown *surf, const void *prop, void **o); static HRESULT WINAPI f_dxgi(FF *f, IUnknown *s, void *p, void **o) { return rexsh_d2_dxgi(f, s, p, o); }
HRESULT rexsh_d2_device(void *fac, IUnknown *dxgi, void **o); HRESULT rexsh_d2_block1(void *fac, const void *d, void *trp, void **out);          /* shimapi428.c */
static HRESULT WINAPI f_dev(FF *f, IUnknown *d, void **o) { return rexsh_d2_device(f, d, o); }
static HRESULT WINAPI f_dev1(FF *f, IUnknown *d, void **o) { return rexsh_d2_device(f, d, o); }
static HRESULT WINAPI f_block1(FF *f, void *d, void *t, void **o) { return rexsh_d2_block1(f, d, t, o); }
static HRESULT WINAPI f_no2(FF *f, void *a, void **o) { (void)f; (void)a; if (o) *o = NULL; return E_NOTIMPL_; }
static HRESULT WINAPI f_no5(FF *f, const GUID *a, void *b, void *c, UINT n, void *e) { (void)f; (void)a; (void)b; (void)c; (void)n; (void)e; return E_NOTIMPL_; }          /* effects of a program's own: not there */
static HRESULT WINAPI f_unreg(FF *f, const GUID *a) { (void)f; (void)a; return (HRESULT)0x88990028L; }                /* D2DERR_EFFECT_IS_NOT_REGISTERED */
static HRESULT WINAPI f_effs(FF *f, GUID *a, UINT n, UINT *back, UINT *all) { (void)f; (void)a; (void)n; if (back) *back = 0; if (all) *all = 0; return S_OK; }
static HRESULT WINAPI f_eff(FF *f, const GUID *a, void **o) { (void)f; (void)a; if (o) *o = NULL; return (HRESULT)0x88990028L; }
static void *const V_FF[] = { (void *)f_qi, (void *)f_add, (void *)f_rel, (void *)f_metrics, (void *)f_dpi, (void *)f_rect, (void *)f_round, (void *)f_ell, (void *)f_group, (void *)f_tran, (void *)f_path, (void *)f_stroke,
    (void *)f_block /* CreateDrawingStateBlock */, (void *)f_no3 /* CreateWicBitmapRenderTarget */, (void *)f_hwnd /* CreateHwndRenderTarget */, (void *)f_dxgi /* CreateDxgiSurfaceRenderTarget */, (void *)f_dc /* CreateDCRenderTarget */,
    (void *)f_dev, (void *)f_stroke1, (void *)f_path, (void *)f_block1, (void *)f_no2 /* CreateGdiMetafile */, (void *)f_no5, (void *)f_no5, (void *)f_unreg, (void *)f_effs, (void *)f_eff, (void *)f_dev1 };          /* ID2D1Factory1, ID2D1Factory2 */
REXAPI HRESULT WINAPI rex_D2D1CreateFactory(int type, REFIID iid, const void *opt, void **out)
{
    FF *f; HRESULT hr; (void)opt; if (!out) return E_INVALIDARG; *out = NULL; if (type != 0 && type != 1) return E_INVALIDARG;
    if ((f = (FF *)mem(sizeof *f)) == NULL) return E_OUTOFMEMORY; f->v = V_FF; f->ref = 1; hr = f_qi(f, iid, out); f_rel(f); return hr;
}
