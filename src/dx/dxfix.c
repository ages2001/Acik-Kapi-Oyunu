/*
 * dxfix.c - RetroExtender DirectX: the usual surface in whole numbers
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * The picture of a level game is made of triangles that all want the same:
 * one filtered texture times the colour of the corners, a depth test, perhaps
 * an alpha test, fog, a blend.  Measured in the XXL 2 demo's first level: 97 %
 * of the pixels, 25 000 triangles and 143 000 runs a picture, a third of the
 * runs one or two pixels long.  With floating point at every run - a hundred
 * operations - most of the time went there on a processor with a slow FPU,
 * and nearly all of it in an emulator.  So a triangle is turned into whole
 * numbers once:
 *
 *  - Is it small or seen straight on, so that perspective moves nothing by
 *    more than an eighth of a pixel, its values are planes: a pixel has
 *    c + x * dx + y * dy, in 16.16.
 *  - In a larger one value / w and 1 / w are planes (with 64 bits).  They are
 *    divided at the ends of pieces of 8 to 64 pixels, so long that a straight
 *    line between the ends stays within a quarter of a pixel: the ground,
 *    whose depth does not change along a line, needs one division for 64.
 *
 * Sums run around at 2^32, and for a texture that repeats that is right: its
 * width is a power of two.
 *
 * The usual surface has its pixel loops here, put together from depth test,
 * texture and output in one go.  Everything else that is drawn from corners -
 * more textures, other blendings, stencil, sizes that are no power of two -
 * has the same planes and goes to rx_pix() (dxras.c), piece by piece.
 */
#include "dxd3d.h"
#include "dxfix.h"

#define RB 0xFF00FFUL
#define ZZ(z) ((DWORD)hi32(z) << 1 & 0xFFFFFF00UL)              /* as the depth buffer has it */
typedef struct { int U, V, dU, dV, f, df; DWORD rb, ag, drb, dag; } SEG;       /* a piece: texels of level 0 in 16.16; colours packed, 8.8 each */
typedef union { float f; int i; } FI;
static int g_rcp[65];                            /* 2^30 / n */

static int ilog(int n) { return n > 0 && !(n & (n - 1)) ? bsr((DWORD)n) : -1; }
int rx_fix_begin(RXRS *r)
{
    const RXSTG *t = &r->s[0]; const RXLEV *l = &t->tex->lev[0][0]; RXFIX *f = &r->f; int lw = ilog(l->w), lh = ilog(l->h);
    if ((t->au != 1 && t->au != 3) || (t->av != 1 && t->av != 3) || (t->au == 1 && lw < 0) || (t->av == 1 && lh < 0)) return 0;
    if ((lw < 0 || lh < 0) && (r->lod || t->top)) return 0;               /* sizes that do not halve evenly: level 0 only */
    f->wu = t->au == 1; f->wv = t->av == 1; f->w = l->w; f->h = l->h; f->fw = l->w * 65536.0f; f->fh = l->h * 65536.0f;
    f->lv = -1;
    return 1;
}
void rx_fix_xy(RXV *v)
{
    float z = v->z; FI x, y; x.f = v->x; y.f = v->y;
    if ((x.i & 0x7FFFFFFF) > 0x463B8000 || (y.i & 0x7FFFFFFF) > 0x463B8000) { v->clip = 0xFFFFFFFFUL; v->X = v->Y = v->Z = 0; return; }       /* over 12000 pixels away, or no number at all */
    v->X = rx_f2i(v->x * 256.0f); v->Y = rx_f2i(v->y * 256.0f);
    v->Z = z > 0 ? z < 1 ? rx_f2i(z * RX_ZSCALE) : 2147483391 : 0;
}
void rx_fix_attr(const RXRS *r, RXV *v)
{
    const float *t = v->t[r->s[0].set]; const RXFIX *f = &r->f; float u = t[0] * f->fw, w = t[1] * f->fh; const float far1 = 1073741824.0f;
    v->big = !((f->wu || (u < far1 && u > -far1)) && (f->wv || (w < far1 && w > -far1)));
    v->U = (int)f2q(u); v->V = (int)f2q(w);
    if (r->fog) v->F = rx_f2i((r->fog == 1 ? v->s[3] * (1.0f / 255.0f) : rx_fogf(r, r->fog == 2 ? (v->q != 0 ? 1.0f / v->q : 1.0f) : v->z)) * 16777216.0f);
}

/* ---- levels ------------------------------------------------------------------ */
static void levels(RXRS *r, int lv, int fr)
{
    RXFIX *f = &r->f; RXTEX *x = r->s[0].tex; RXLEV *a = &x->lev[0][lv], *b = &x->lev[0][fr ? lv + 1 : lv]; int k = lv;
    if (lv != f->lv || (fr != 0) != (f->fr != 0)) {
        rx_lev_texels(a, x->pal); if (b != a) rx_lev_texels(b, x->pal);
        f->ta = a->argb; f->tb = b->argb; f->apa = a->ap; f->apb = b->ap; f->wa = a->w; f->ha = a->h; f->wb = b->w; f->hb = b->h; f->na = a->noa ? 0xFF0000UL : 0; f->nb = b->noa ? 0xFF0000UL : 0;
        while (k && f->w >> k == 0) k--;         /* (a side that is down to one texel stays there) */
        f->su = k; k = lv; while (k && f->h >> k == 0) k--;
        f->sv = k; f->bu = b->w < a->w; f->bv = b->h < a->h;
    }
    f->lv = lv; f->fr = fr;
}
/* the level, in sixteenths: by how many texels of level 0 a pixel moves along x and along y (16.16) */
static int lod16(const RXSTG *t, int ux, int vx, int uy, int vy)
{
    int s = 8, i; DWORD a, c, m;
    ux = ABSI(ux); vx = ABSI(vx); uy = ABSI(uy); vy = ABSI(vy); m = (DWORD)(ux | vx | uy | vy) & 0x7FFFFFFFUL;
    if (m >> 23) s = bsr(m) - 14;
    ux >>= s; vx >>= s; uy >>= s; vy >>= s; a = (DWORD)(ux * ux) + (DWORD)(vx * vx); c = (DWORD)(uy * uy) + (DWORD)(vy * vy); if (c > a) a = c;
    if (!a) return -128;
    i = bsr(a); return ((i - 2 * (16 - s)) * 16 + (int)((i >= 4 ? a >> (i - 4) : a << (4 - i)) & 15)) / 2 + t->bias16;
}
static void setlod(RXRS *r, int st, int l)       /* stage st reads that level */
{
    const RXSTG *t = &r->s[st]; int fr = 0, n = t->tex->nlev, lin = t->mag == 2;
    if (t->min != t->mag || (t->mip && n > 1)) {
        lin = (l > 0 ? t->min : t->mag) == 2;
        if (!t->mip || l < 0) l = 0; else if (t->mip == 2) { fr = (l & 15) * 16; l >>= 4; } else l = (l + 8) >> 4;
    } else l = 0;
    if (l < t->top) { l = t->top; fr = 0; }
    if (l >= n - 1) { l = n - 1; fr = 0; }
    r->lv[st] = l; r->frc[st] = fr; r->lin[st] = lin;
    if (r->solid && (l != r->f.lv || fr != r->f.fr)) levels(r, l, fr);
}
void rx_lod(RXRS *r, int st, int ux, int vx, int uy, int vy) { setlod(r, st, r->lod ? lod16(&r->s[st], ux, vx, uy, vy) : 0); }

/* ---- pixels ------------------------------------------------------------------- */
/* four texels around (U, V), mixed: X red and blue, Y alpha and green */
#define MIX4(K, L, M, N, F, E, X, Y) { DWORD f_ = (F), e_ = (E), k_ = (K), l_ = (L), m_ = (M), n_ = (N), g_, h_; \
    X = ((k_ & RB) + ((((l_ & RB) - (k_ & RB)) * f_) >> 8)) & RB; Y = (((k_ >> 8) & RB) + (((((l_ >> 8) & RB) - ((k_ >> 8) & RB)) * f_) >> 8)) & RB; \
    g_ = ((m_ & RB) + ((((n_ & RB) - (m_ & RB)) * f_) >> 8)) & RB; h_ = (((m_ >> 8) & RB) + (((((n_ >> 8) & RB) - ((m_ >> 8) & RB)) * f_) >> 8)) & RB; \
    X = (X + (((g_ - X) * e_) >> 8)) & RB; Y = (Y + (((h_ - Y) * e_) >> 8)) & RB; }
#define TEXEL(T, A, WM, HM, U, V, X, Y) { int u_ = (U) >> 16, v_ = (V) >> 16, a_ = u_ & (WM), b_ = (u_ + 1) & (WM); const DWORD *p_ = (T) + (v_ & (HM)) * (A), *q_ = (T) + ((v_ + 1) & (HM)) * (A); \
    MIX4(p_[a_], p_[b_], q_[a_], q_[b_], (DWORD)(U) >> 8 & 0xFF, (DWORD)(V) >> 8 & 0xFF, X, Y) }
#define TWO(X, Y, X2, Y2) X = (X + (((X2 - X) * fr) >> 8)) & RB; Y = (Y + (((Y2 - Y) * fr) >> 8)) & RB;
#define FETCH1 TEXEL(ta, apa, wm, hm, U, V, X, Y) Y |= noa;
#define FETCH2 { DWORD X2, Y2; int U2 = (U >> bu) - ou, V2 = (V >> bv) - ov; TEXEL(ta, apa, wm, hm, U, V, X, Y) TEXEL(tb, apb, wn, hn, U2, V2, X2, Y2) TWO(X, Y, X2, Y2) Y |= noa; }
/* at the edge of a texture that is not repeated */
static void edgetex(const DWORD *t, int ap, int w, int h, int wu, int wv, int U, int V, DWORD *X, DWORD *Y)
{
    int a = U >> 16, b = a + 1, c = V >> 16, d = c + 1; const DWORD *p, *q; DWORD x, y;
    if (wu) { a &= w - 1; b &= w - 1; } else { if (a < 0) a = 0; else if (a >= w) a = w - 1; if (b < 0) b = 0; else if (b >= w) b = w - 1; }
    if (wv) { c &= h - 1; d &= h - 1; } else { if (c < 0) c = 0; else if (c >= h) c = h - 1; if (d < 0) d = 0; else if (d >= h) d = h - 1; }
    p = t + c * ap; q = t + d * ap;
    MIX4(p[a], p[b], q[a], q[b], (DWORD)U >> 8 & 0xFF, (DWORD)V >> 8 & 0xFF, x, y)
    *X = x; *Y = y;
}
#define FETCHE { edgetex(ta, apa, f->wa, f->ha, f->wu, f->wv, U, V, &X, &Y); if (fr) { DWORD X2, Y2; edgetex(tb, apb, f->wb, f->hb, f->wu, f->wv, (U >> bu) - ou, (V >> bv) - ov, &X2, &Y2); TWO(X, Y, X2, Y2) } Y |= noa; }
#define COLOUR ((X & 0xFF) * ((rb >> 8 & 0xFF) + 1) >> 8 | ((X >> 16) * ((rb >> 24) + 1) << 8 & 0xFF0000UL) | ((Y & 0xFF) * ((ag >> 8 & 0xFF) + 1) & 0xFF00))
#define STEP z += dz; U += dU; V += dV; rb += drb; ag += dag;
#define PLAIN(FETCH) for (i = 0; i < n; i++) { DWORD zz = ZZ(z), zo = zb[i]; if (zz <= (zo & 0xFFFFFF00UL)) { DWORD X, Y; if (wr) zb[i] = zz | (zo & 0xFF); FETCH d[i] = COLOUR | ((Y >> 16) * ((ag >> 24) + 1) << 16 & 0xFF000000UL); } STEP }
static DWORD adds(DWORD a, DWORD b)              /* saturating, four channels */
{
    DWORD l = (a & RB) + (b & RB), h = ((a >> 8) & RB) + ((b >> 8) & RB), c;
    c = l & 0x1000100UL; l = (l | (c - (c >> 8))) & RB; c = h & 0x1000100UL; h = (h | (c - (c >> 8))) & RB;
    return l | (h << 8);
}
static int passes(int t, DWORD a, DWORD ref)     /* the alpha test */
{
    switch (t) { case 2: return a < ref; case 3: return a == ref; case 4: return a <= ref; case 5: return a > ref; case 6: return a != ref; case 7: return a >= ref; default: return 1; }
}
#define FULL(FETCH) for (i = 0; i < n; i++, fg += df) { DWORD zz = ZZ(z), zo = zb[i]; if (zz <= (zo & 0xFFFFFF00UL)) { DWORD X, Y, al, o; FETCH al = (Y >> 16) * ((ag >> 24) + 1) >> 8; \
    if (test == 0 || (test == 5 ? al > ref : test == 7 ? al >= ref : passes(test, al, ref))) { \
        if (wr) zb[i] = zz | (zo & 0xFF); \
        if (al || !blend) { \
            o = COLOUR; \
            if (r->fog) { DWORD v = fg < 0 ? 0 : fg > 0xFFFFFF ? 256 : (DWORD)fg >> 16, w = 256 - v; o = (((o & RB) * v + frb * w) >> 8 & RB) | (((o & 0xFF00) * v + fgr * w) >> 8 & 0xFF00); } \
            if (!blend || (blend == 1 && al == 255)) d[i] = o | (al << 24); \
            else if (blend == 1) { DWORD p = d[i], k = al + (al >> 7), q = 256 - k; o |= al << 24; d[i] = (((o & RB) * k + (p & RB) * q) >> 8 & RB) | (((o >> 8 & RB) * k + (p >> 8 & RB) * q) & 0xFF00FF00UL); } \
            else { DWORD k = al + (al >> 7); o |= al << 24; d[i] = adds(d[i], ((o & RB) * k >> 8 & RB) | ((o >> 8 & RB) * k & 0xFF00FF00UL)); } } } } STEP }
/* n pixels (up to 64) of a piece */
static void piece(RXRS *r, DWORD *d, DWORD *zb, __int64 z, int n, const SEG *s)
{
    const RXFIX *f = &r->f; const __int64 dz = r->zx; const DWORD *ta = f->ta, *tb = f->tb; const int apa = f->apa, apb = f->apb, bu = f->bu, bv = f->bv, ou = bu ? 0x4000 : 0, ov = bv ? 0x4000 : 0, wr = r->zwrite, dU = s->dU >> f->su, dV = s->dV >> f->sv;
    int U = (s->U >> f->su) - 0x7F80, V = (s->V >> f->sv) - 0x7F80, i, wm = f->wa - 1, hm = f->ha - 1, wn = f->wb - 1, hn = f->hb - 1, edge = 0; DWORD rb = s->rb, ag = s->ag; const DWORD drb = s->drb, dag = s->dag, fr = (DWORD)f->fr, noa = f->na;
    if (!ta || !tb) return;                      /* (no memory for the texture) */
    if (!f->wu) {                                /* does the piece touch the texture's border? */
        int a = U, b = U + dU * (n - 1); if (b < a) { b = a; a = U + dU * (n - 1); }
        if (a < 0 || b >> 16 >= wm || (fr && ((a >> bu) - ou < 0 || ((b >> bu) - ou) >> 16 >= wn))) edge = 1;
        wm = wn = -1;
    }
    if (!f->wv) {
        int a = V, b = V + dV * (n - 1); if (b < a) { b = a; a = V + dV * (n - 1); }
        if (a < 0 || b >> 16 >= hm || (fr && ((a >> bv) - ov < 0 || ((b >> bv) - ov) >> 16 >= hn))) edge = 1;
        hm = hn = -1;
    }
    if (!r->blend && !r->fog && (!r->atest || r->atest == 8)) {
        if (edge) PLAIN(FETCHE) else if (fr) PLAIN(FETCH2) else PLAIN(FETCH1)
    } else {
        const int test = r->atest == 8 ? 0 : r->atest, blend = r->blend, df = s->df; const DWORD ref = (DWORD)r->aref, frb = r->fogc & RB, fgr = r->fogc & 0xFF00; int fg = s->f;
        if (edge) FULL(FETCHE) else if (fr) FULL(FETCH2) else FULL(FETCH1)
    }
}

/* ---- triangles ----------------------------------------------------------------- */
/* a value that is a plane: va at corner a, v1 and v2 more at b and c */
static void plane(RXFIX *f, int k, const RXGEO *g, int va, int v1, int v2)
{
    int x = 0, y = 0;
    if (!g->thin && (v1 | v2)) {
        x = crss(v1, g->y2, v2, g->y1, g->s); y = crss(v2, g->x1, v1, g->x2, g->s);
        if (g->sh >= 32) { x = mulh(x, g->ir) >> (g->sh - 32); y = mulh(y, g->ir) >> (g->sh - 32); } else { x = muls(x, g->ir, g->sh); y = muls(y, g->ir, g->sh); }
    }
    f->dx[k] = x; f->dy[k] = y; f->c[k] = va - muls(x, g->ax, 8) - muls(y, g->ay, 8);
}
typedef struct { double x1, y1, x2, y2, fx, fy; int xr, yr; } GD;
static __int64 mulqs(__int64 v, int x) { return x < 0 ? -mulq(v, (DWORD)-x) : mulq(v, (DWORD)x); }
static void plane64(RXFIX *f, int k, const GD *g, double va, double v1, double v2, int e)
{
    union { double d; DWORD w[2]; } s; double x, y; s.w[0] = 0; s.w[1] = (DWORD)(1023 + 32 + e) << 20;       /* 2^(e + 32) */
    x = (v1 * g->y2 - v2 * g->y1) * s.d; y = (v2 * g->x1 - v1 * g->x2) * s.d;
    f->nx[k] = f2q(x); f->ny[k] = f2q(y); f->nc[k] = f2q(va * s.d + g->fx * x + g->fy * y) - mulqs(f->nx[k], g->xr) - mulqs(f->ny[k], g->yr);
}
static int most(float a, float b, float c)       /* the largest one's bits */
{
    FI x, y, z; x.f = a; y.f = b; z.f = c; x.i &= 0x7FFFFFFF; y.i &= 0x7FFFFFFF; z.i &= 0x7FFFFFFF;
    if (y.i > x.i) x.i = y.i;
    return z.i > x.i ? z.i : x.i;
}
static void over(RXFIX *f, int k, const GD *g, const RXV *a, const RXV *b, const RXV *c, float va, float vb, float vc)      /* value / w */
{
    int e; va *= a->q; vb *= b->q; vc *= c->q;
    e = 29 - ((most(va, vb, vc) >> 23) - 127);   /* the largest one has 30 bits */
    if (e > 16 + f->eq) e = 16 + f->eq;
    f->sk[k] = 46 - f->eq + e; plane64(f, k, g, va, (double)vb - va, (double)vc - va, e);
}
/* The coordinate k of a texture at the three corners, in texels.  Far away
 * from 0 whole repetitions are taken off (of a mirrored one, pairs of them),
 * or it would lose its fraction; 0: too far away for whole numbers. */
static int coords(const RXRS *r, int k, int mode, const RXV *a, const RXV *b, const RXV *c, float *o)
{
    const int i = r->al[k]; const float w = r->mul[k] * (1.0f / 65536.0f); FI u, v, x; float q = 0;
    u.f = ((const float *)a)[i]; v.f = ((const float *)b)[i]; x.f = ((const float *)c)[i];
    if ((u.i & 0x7FFFFFFF) > 0x41800000 && (mode == 1 || mode == 2)) { if ((u.i & 0x7FFFFFFF) > 0x4E000000) return 0; q = mode == 1 ? (float)rx_f2i(u.f) : 2.0f * (float)rx_f2i(u.f * 0.5f); }
    o[0] = (u.f - q) * w; o[1] = (v.f - q) * w; o[2] = (x.f - q) * w;
    return most(o[0], o[1], o[2]) < 0x46800000;  /* 16384 texels */
}
#define BYTEAT(v, n) ((int)((v) >> (n) * 8 & 255))
int rx_fix_tri(RXRS *r, const RXV *a, const RXV *b, const RXV *c, const RXGEO *g)
{
    RXFIX *f = &r->f; FI qa, qb, qc; int lo, hi, i, j, k, m; const int na = r->nact; float t[RX_MAXAT][3];
    if (r->solid && (a->big | b->big | c->big)) return 0;
    if (!g_rcp[1]) for (i = 1; i < 65; i++) g_rcp[i] = 0x40000000 / i;
    qa.f = a->q; qb.f = b->q; qc.f = c->q; lo = hi = qa.i; if (qb.i < lo) lo = qb.i; if (qb.i > hi) hi = qb.i; if (qc.i < lo) lo = qc.i; if (qc.i > hi) hi = qc.i;
    if (lo <= 0 && lo != hi) return 0;           /* behind the eye */
    /* The bits of two numbers above 0 differ by at least their relative
     * difference * 2^23: with the longest side in pixels, a quarter of that is
     * how far a straight line is from the right place. */
    m = RX_MAX(RX_MAX(ABSI(g->x1), ABSI(g->x2)), ABSI(g->x1 - g->x2)); i = RX_MAX(RX_MAX(ABSI(g->y1), ABSI(g->y2)), ABSI(g->y1 - g->y2)); if (i > m) m = i;
    f->aff = hi - lo < 0x4000000 && mulh((hi - lo) << 4, m) < 4;
    if (!r->solid || !f->aff) for (i = 0; i < r->nst; i++) if (r->s[i].use) {
        k = r->at[r->s[i].set]; if (!coords(r, k, r->s[i].au, a, b, c, t[k]) || !coords(r, k + 1, r->s[i].av, a, b, c, t[k + 1])) return 0;
    }
    if (f->aff) {
        for (i = 0; i < na; i++) {
            k = r->act[i];
            if (k < r->ad + 4) { j = k - r->ad; m = BYTEAT(a->dc, j) << 16; plane(f, k, g, m, (BYTEAT(b->dc, j) << 16) - m, (BYTEAT(c->dc, j) << 16) - m); }
            else if (k < r->ta) {
                if (k >= r->rawat) { const int i4 = r->al[k]; const float w = r->mul[k]; m = rx_f2i(((const float *)a)[i4] * w); plane(f, k, g, m, rx_f2i(((const float *)b)[i4] * w) - m, rx_f2i(((const float *)c)[i4] * w) - m); }
                else if (k == r->af) { m = rx_f2i(a->s[3] * r->mul[k]); plane(f, k, g, m, rx_f2i(b->s[3] * r->mul[k]) - m, rx_f2i(c->s[3] * r->mul[k]) - m); }
                else { j = k - r->as; m = BYTEAT(a->sc, j) << 16; plane(f, k, g, m, (BYTEAT(b->sc, j) << 16) - m, (BYTEAT(c->sc, j) << 16) - m); }
            } else if (r->solid) { if (k == r->ta) plane(f, k, g, a->U, b->U - a->U, c->U - a->U); else plane(f, k, g, a->V, b->V - a->V, c->V - a->V); }
            else { m = rx_f2i(t[k][0] * 65536.0f); plane(f, k, g, m, rx_f2i(t[k][1] * 65536.0f) - m, rx_f2i(t[k][2] * 65536.0f) - m); }
        }
        if (r->fog > 1) {
            if (!r->solid) { RXV *v[3]; v[0] = (RXV *)a; v[1] = (RXV *)b; v[2] = (RXV *)c; for (i = 0; i < 3; i++) v[i]->F = rx_f2i(rx_fogf(r, r->fog == 2 ? (v[i]->q != 0 ? 1.0f / v[i]->q : 1.0f) : v[i]->z) * 16777216.0f); }
            plane(f, RX_FOGAT, g, a->F, b->F - a->F, c->F - a->F);
        }
        for (i = 0; i < r->nst; i++) if (r->s[i].use) { k = r->at[r->s[i].set]; rx_lod(r, i, f->dx[k], f->dx[k + 1], f->dy[k], f->dy[k + 1]); }
    } else {
        GD d; const double q = 256.0 / q2d(g->det);
        d.x1 = g->x1 * q; d.y1 = g->y1 * q; d.x2 = g->x2 * q; d.y2 = g->y2 * q; d.xr = g->ax >> 8; d.yr = g->ay >> 8; d.fx = -(g->ax & 255) / 256.0; d.fy = -(g->ay & 255) / 256.0;
        f->eq = 29 - ((hi >> 23) - 127); plane64(f, 1, &d, a->q, (double)b->q - a->q, (double)c->q - a->q, f->eq);
        for (i = 0; i < na; i++) {
            k = r->act[i]; j = r->al[k];
            if (k >= r->ta) over(f, k, &d, a, b, c, t[k][0], t[k][1], t[k][2]);
            else { const float w = r->mul[k] * (1.0f / 65536.0f); over(f, k, &d, a, b, c, ((const float *)a)[j] * w, ((const float *)b)[j] * w, ((const float *)c)[j] * w); }
        }
    }
    return 1;
}
/* 1 / q: R * 2^(L - 62) */
#define RECIP(Q, R, L) { int h_ = hi32(Q); if (h_ < 1) { R = 0x7FFFFFFF; L = 31; } else { L = 31 - bsr((DWORD)h_); R = (int)rcp62(norm(Q, L)); } }
static int quot(int n, int R, int sh) { return sh >= 32 ? mulh(n, R) >> (sh - 32) : sh > 0 ? muls(n, R, sh) : 0; }
static int slope(int v, int R, int L) { v = mulh(v, R); return L <= 6 ? v >> (6 - L) : v << (L - 6); }          /* v / q in 8.24 */
static int fogat(const RXRS *r, __int64 q, __int64 z)
{
    float w; if (r->fog == 3) w = (float)(hi32(z) * (1.0 / RX_ZSCALE));
    else { union { double d; DWORD w[2]; } s; s.w[0] = 0; s.w[1] = (DWORD)(1023 + 32 + r->f.eq) << 20; w = (float)(s.d / q2d(q)); }
    return rx_f2i(rx_fogf(r, w) * 16777216.0f);
}
/* the level of stage s at a place whose 1 / q is R, L and whose values are P */
static int lodat(const RXRS *r, int s, int R, int L, const int *P)
{
    const RXFIX *f = &r->f; const int u = r->at[r->s[s].set], v = u + 1, su = f->sk[u] - L, sv = f->sk[v] - L, gx = slope(hi32(f->nx[1]), R, L), gy = slope(hi32(f->ny[1]), R, L);
    return lod16(&r->s[s], quot(hi32(f->nx[u]), R, su) - muls(P[u], gx, 24), quot(hi32(f->nx[v]), R, sv) - muls(P[v], gx, 24), quot(hi32(f->ny[u]), R, su) - muls(P[u], gy, 24), quot(hi32(f->ny[v]), R, sv) - muls(P[v], gy, 24));
}
/* a piece whose values are in I and J */
static void run(RXRS *r, DWORD *d, DWORD *zb, int y, int x, __int64 z, int n)
{
    if (r->solid) {
        SEG s; const int *I = r->I, *J = r->J; int k = r->ta; s.U = I[k]; s.V = I[k + 1]; s.dU = J[k]; s.dV = J[k + 1];
        if (r->dk) { DWORD c = r->kdv; s.rb = (c & RB) << 8; s.ag = c & 0xFF00FF00UL; s.drb = s.dag = 0; }
        else {
            k = r->ad; s.rb = ((DWORD)((I[k + 2] + 0x8000) >> 8) << 16) + (DWORD)((I[k] + 0x8000) >> 8); s.ag = ((DWORD)((I[k + 3] + 0x8000) >> 8) << 16) + (DWORD)((I[k + 1] + 0x8000) >> 8);
            s.drb = ((DWORD)(J[k + 2] >> 8) << 16) + (DWORD)(J[k] >> 8); s.dag = ((DWORD)(J[k + 3] >> 8) << 16) + (DWORD)(J[k + 1] >> 8);
        }
        if (r->fog) { k = r->fog == 1 ? r->af : RX_FOGAT; s.f = I[k]; s.df = J[k]; } else s.f = s.df = 0;
        piece(r, d, zb, z, n, &s);
    } else { r->Z = z; rx_pix(r, y, x, n); }
}
void rx_fix_run(RXRS *r, int y, int x, int n)
{
    RXFIX *f = &r->f; DWORD *d = NULL, *zb = NULL; __int64 z = r->zc + mulq(r->zy, (DWORD)y) + mulq(r->zx, (DWORD)x); int i, k, m, s, *I = r->I, *J = r->J; const int na = r->nact, *act = r->act;
    if (r->trim) {                               /* what is hidden at the ends costs a look at the depth buffer and no more */
        __int64 e; const __int64 dz = r->zx; zb = (DWORD *)(r->zb->bits + y * r->zb->pitch) + x;
        for (i = 0; i < n && ZZ(z) > (zb[i] & 0xFFFFFF00UL); i++) z += dz;
        if (i == n) return;
        for (e = z + mulq(dz, (DWORD)(n - 1 - i)); ZZ(e) > (zb[n - 1] & 0xFFFFFF00UL); n--) e -= dz;
        x += i; zb += i; n -= i;
    }
    if (r->solid) d = (DWORD *)(r->rt->bits + y * r->rt->pitch) + x;
    r->dZ = r->zx;
    if (f->aff) {
        for (i = 0; i < na; i++) { k = act[i]; I[k] = f->c[k] + y * f->dy[k] + x * f->dx[k]; J[k] = f->dx[k]; }
        if (r->fog > 1) { I[RX_FOGAT] = f->c[RX_FOGAT] + y * f->dy[RX_FOGAT] + x * f->dx[RX_FOGAT]; J[RX_FOGAT] = f->dx[RX_FOGAT]; }
        for (;;) {
            m = n > 64 ? 64 : n; run(r, d, zb, y, x, z, m);
            if ((n -= m) == 0) return;
            d += m; zb += m; x += m; z += mulq(r->zx, (DWORD)m); for (i = 0; i < na; i++) { k = act[i]; I[k] += J[k] * m; }
            if (r->fog > 1) I[RX_FOGAT] += J[RX_FOGAT] * m;
        }
    } else {
        __int64 q = f->nc[1] + mulq(f->ny[1], (DWORD)y) + mulq(f->nx[1], (DWORD)x), N[RX_MAXAT]; int E[RX_MAXAT], R, L, c = hi32(f->nx[1]), l0[8], l1[8]; const int nst = r->nst; c = ABSI(c) + 1;
        RECIP(q, R, L)
        for (i = 0; i < na; i++) { k = act[i]; N[k] = f->nc[k] + mulq(f->ny[k], (DWORD)y) + mulq(f->nx[k], (DWORD)x); I[k] = quot(hi32(N[k]), R, f->sk[k] - L); }
        if (r->fog > 1) I[RX_FOGAT] = fogat(r, q, z);
        for (s = 0; s < nst; s++) if (r->s[s].use) { l0[s] = l1[s] = r->lod ? lodat(r, s, R, L, I) : 0; setlod(r, s, l0[s]); }
        for (;;) {
            int h = hi32(q), lm, len, last, even = 1; m = h >> 12 >= c ? 64 : h >> 10 >= c ? 32 : h >> 8 >= c ? 16 : 8; lm = bsr((DWORD)m);       /* m * m * (change of q) <= q */
            last = n <= m; if (last) m = n;
            len = last ? n - 1 : m;              /* the other end: the run's last pixel, or the first one of the next piece */
            if (len) {
                q += mulq(f->nx[1], (DWORD)len); RECIP(q, R, L)
                for (i = 0; i < na; i++) {
                    k = act[i]; N[k] += mulq(f->nx[k], (DWORD)len); E[k] = quot(hi32(N[k]), R, f->sk[k] - L);
                    J[k] = last ? muls(E[k] - I[k], g_rcp[len], 30) : (E[k] - I[k]) >> lm;
                }
                if (r->fog > 1) { k = RX_FOGAT; E[k] = fogat(r, q, z + mulq(r->zx, (DWORD)len)); J[k] = last ? muls(E[k] - I[k], g_rcp[len], 30) : (E[k] - I[k]) >> lm; }
            } else { for (i = 0; i < na; i++) J[act[i]] = 0; J[RX_FOGAT] = 0; }
            if (r->lod) {                        /* the level in its middle; where it changes, every 16 pixels */
                for (s = 0; s < nst; s++) if (r->s[s].use) { if (len) l1[s] = lodat(r, s, R, L, E); if (l1[s] != l0[s]) even = 0; }
                if (!even && m <= 16) { for (s = 0; s < nst; s++) if (r->s[s].use) setlod(r, s, (l0[s] + l1[s]) >> 1); even = 1; }
            }
            if (even) {
                run(r, d, zb, y, x, z, m);
                if (last) return;
                d += m; zb += m; x += m; z += mulq(r->zx, (DWORD)m);
            } else {
                int parts = (m + 15) >> 4, p, w;
                for (p = 0; p < parts; p++) {
                    w = p == parts - 1 ? m - 16 * p : 16;
                    for (s = 0; s < nst; s++) if (r->s[s].use) setlod(r, s, l0[s] + (l1[s] - l0[s]) * (2 * p + 1) / (2 * parts));
                    run(r, d, zb, y, x, z, w);
                    d += w; zb += w; x += w; z += mulq(r->zx, (DWORD)w); for (i = 0; i < na; i++) { k = act[i]; I[k] += J[k] * w; }
                    if (r->fog > 1) I[RX_FOGAT] += J[RX_FOGAT] * w;
                }
                if (last) return;
            }
            n -= m; for (i = 0; i < na; i++) { k = act[i]; I[k] = E[k]; }
            if (r->fog > 1) I[RX_FOGAT] = E[RX_FOGAT];
            if (r->lod) for (s = 0; s < nst; s++) if (r->s[s].use && l0[s] != l1[s]) { l0[s] = l1[s]; setlod(r, s, l1[s]); }
        }
    }
}
