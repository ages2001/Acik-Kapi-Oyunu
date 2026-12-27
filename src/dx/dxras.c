/*
 * dxras.c - RetroExtender DirectX: the rasteriser
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A triangle becomes horizontal runs; a run is worked on as a whole, one step
 * after the other (depth, texture, texture stages, fog, alpha test, blending)
 * in small arrays of A8R8G8B8 pixels.  Each step is one short loop, chosen
 * once per run and not per pixel, and a step with nothing to do hands on the
 * pointer it was given: a sprite drawn 1:1 is read straight from its texture.
 * Everything per pixel is integer arithmetic (a 486 or Pentium has nothing
 * better, and an emulated processor even less); floating point is used per
 * triangle, per run and - where the picture has perspective - at every 16th
 * pixel, between which coordinates and colours run in straight lines.
 *
 * Rules of Direct3D 8 / 9: pixel centres lie on whole coordinates, a centre
 * on a left or top edge belongs to the triangle.
 */
#include <stddef.h>
#include <math.h>
#include "dxd3d.h"
#include "dxfix.h"
#include "dxsh.h"

typedef const DWORD *CP;
#define CH(v, k) (((v) >> (k)) & 0xFF)
#define RB 0xFF00FFUL

int rx_lev_init(RXLEV *l, DWORD fmt, int w, int h)
{
    memset(l, 0, sizeof *l);
    l->fmt = fmt; l->w = w; l->h = h; l->pitch = rx_pitch(fmt, w); l->dirty = 1;
    { const RXFMT *f = rx_fmt(fmt); l->noa = (BYTE)(f && !f->an && fmt != RXF_P8); }
    l->bits = (BYTE *)rx_alloc((DWORD)l->pitch * rx_rows(fmt, h) + 16);
    if (l->bits && (fmt == RXF_A8R8G8B8 || fmt == RXF_X8R8G8B8)) { l->argb = (DWORD *)l->bits; l->ap = l->pitch / 4; }
    return l->bits != NULL;
}
void rx_lev_free(RXLEV *l)
{
    if (l->argb != (DWORD *)l->bits) rx_free(l->argb);
    if (!l->ext) rx_free(l->bits);
    rx_free(l->rows); l->bits = l->rows = NULL; l->argb = NULL;
}
static void keyout(RXLEV *l)                     /* texels of the colour key get alpha 0 */
{
    const RXFMT *f = rx_fmt(l->fmt); int y, x, b;
    if (!f) return;
    for (b = f->bits / 8, y = 0; y < l->h; y++) {
        const BYTE *p = l->bits + y * l->pitch; DWORD *d = l->argb + y * l->ap, v;
        for (x = 0; x < l->w; x++, p += b) {
            v = (b == 1 ? *p : b == 2 ? *(const WORD *)p : b == 4 ? *(const DWORD *)p : (DWORD)p[0] | ((DWORD)p[1] << 8) | ((DWORD)p[2] << 16)) & l->kmask;
            if (v >= l->klo && v <= l->khi) d[x] &= 0xFFFFFFUL; else if (!f->an) d[x] |= 0xFF000000UL;
        }
    }
}
void rx_lev_texels(RXLEV *l, const DWORD *pal)
{
    int y;
    if ((l->argb && !l->dirty) || !l->bits) return;            /* (no bits: a surface that is gone, see d3d7.c) */
    if (l->rows) memset(l->rows, 0, l->h);
    if (l->argb == (DWORD *)l->bits) { l->dirty = 0; return; }
    if (!l->argb) { l->argb = (DWORD *)rx_alloc((DWORD)l->w * l->h * 4 + 16); l->ap = l->w; if (!l->argb) return; }
    if (rx_isdxt(l->fmt)) rx_dxt32(l->fmt, l->bits, l->pitch, l->w, l->h, l->argb, l->ap);
    else for (y = 0; y < l->h; y++) rx_to32(l->fmt, l->bits + y * l->pitch, l->argb + y * l->ap, l->w, pal);
    if (l->keyed) keyout(l);
    l->dirty = 0;
}

static float g_rcp[RXN + 1];
static void fillk(DWORD *b, DWORD v, int n) { int i; for (i = 0; i < n; i++) b[i] = v; }
/* two 8-bit values side by side, times a (0..256) */
#define MULRB(v, a) ((((v) & RB) * (a) >> 8) & RB)
static DWORD mul4(DWORD a, DWORD b)
{
    return ((CH(a, 24) * (CH(b, 24) + 1) << 16) & 0xFF000000UL) | ((CH(a, 16) * (CH(b, 16) + 1) << 8) & 0xFF0000UL) |
           ((CH(a, 8) * (CH(b, 8) + 1)) & 0xFF00) | ((a & 0xFF) * ((b & 0xFF) + 1) >> 8);
}
static DWORD adds(DWORD a, DWORD b)              /* saturating, four channels */
{
    DWORD l = (a & RB) + (b & RB), h = ((a >> 8) & RB) + ((b >> 8) & RB), c;
    c = l & 0x1000100UL; l = (l | (c - (c >> 8))) & RB; c = h & 0x1000100UL; h = (h | (c - (c >> 8))) & RB;
    return l | (h << 8);
}
static DWORD subs(DWORD a, DWORD b)
{
    DWORD o = 0; int k, v;
    for (k = 0; k < 32; k += 8) { v = (int)CH(a, k) - (int)CH(b, k); if (v > 0) o |= (DWORD)v << k; }
    return o;
}
static DWORD lerp4(DWORD a, DWORD b, DWORD f)    /* a + (b - a) * f/256 */
{
    DWORD rb = ((a & RB) + ((((b & RB) - (a & RB)) * f) >> 8)) & RB, ag = (((a >> 8) & RB) + (((((b >> 8) & RB) - ((a >> 8) & RB)) * f) >> 8)) & RB;
    return rb | (ag << 8);
}

/* ---- textures ------------------------------------------------------------ */
static int wrapi(int i, int n, int mode)         /* -1: the border colour */
{
    switch (mode) {
    case 2: i %= 2 * n; if (i < 0) i += 2 * n; return i < n ? i : 2 * n - 1 - i;
    case 3: return i < 0 ? 0 : i >= n ? n - 1 : i;
    case 4: return i < 0 || i >= n ? -1 : i;
    case 5: if (i < 0) i = -i - 1; return i >= n ? n - 1 : i;
    default: if (!(n & (n - 1))) return i & (n - 1); i %= n; return i < 0 ? i + n : i;
    }
}
static float reduce(float u, int mode, int n)    /* whole periods taken off, so that fixed point is enough for n texels */
{
    const float m = 16384.0f / n;
    if (mode == 2) return u - 2.0f * rx_f2i(u * 0.5f - 0.5f);
    if (mode == 3 || mode == 4 || mode == 5) return u < -m ? -m : u > m ? m : u;
    return u - rx_f2i(u - 0.5f);
}
/* filtered points of a run that lies inside the texture; with masks (width and height - 1), of one that is repeated */
static void inside(const DWORD *tx, int ap, int U, int V, int dU, int dV, int wm, int hm, DWORD noa, DWORD *o, int n)
{
    int i;
    for (i = 0; i < n; i++, U += dU, V += dV) {
        int u = U >> 16, v = V >> 16, k = u & wm, m = (u + 1) & wm; const DWORD *p = tx + (v & hm) * ap, *q = tx + ((v + 1) & hm) * ap; DWORD f = (U >> 8) & 0xFF, e = (V >> 8) & 0xFF, a = p[k], b = p[m], c = q[k], d = q[m], x, y, x2, y2;
        x = ((a & RB) + ((((b & RB) - (a & RB)) * f) >> 8)) & RB; y = (((a >> 8) & RB) + (((((b >> 8) & RB) - ((a >> 8) & RB)) * f) >> 8)) & RB;
        x2 = ((c & RB) + ((((d & RB) - (c & RB)) * f) >> 8)) & RB; y2 = (((c >> 8) & RB) + (((((d >> 8) & RB) - ((c >> 8) & RB)) * f) >> 8)) & RB;
        x = (x + (((x2 - x) * e) >> 8)) & RB; y = (y + (((y2 - y) * e) >> 8)) & RB;
        o[i] = x | (y << 8) | noa;
    }
}
/* the pixels *a to *b - 1 of a run at which U (16.16, d per pixel) names a texel that has a right neighbour among n */
static void part(int U, int d, int n, int *a, int *b)
{
    int hi = ((n - 1) << 16) - 1, i, k;
    if (U >= 0 && U <= hi && U + d * (*b - 1) >= 0 && U + d * (*b - 1) <= hi) return;
    if (!d || n < 2) { if (U < 0 || U > hi || n < 2) *b = *a; return; }
    if (d > 0) { i = U < 0 ? (-U + d - 1) / d : 0; k = U > hi ? 0 : (hi - U) / d + 1; }
    else { i = U > hi ? (U - hi - d - 1) / -d : 0; k = U < 0 ? 0 : U / -d + 1; }
    if (i > *a) *a = i;
    if (k < *b) *b = k;
    if (*b < *a) *b = *a;
}
/* one level of a texture along a run: U, V in its texels (16.16), dU, dV per pixel */
static CP fetch(RXRS *r, const RXSTG *t, RXLEV *l, int U, int V, int dU, int dV, int lin, DWORD *o, int n)
{
    const DWORD *tx; int ap, W = l->w, H = l->h, i, u1, v1; DWORD noa = l->noa ? 0xFF000000UL : 0;
    rx_lev_texels(l, t->tex->pal);
    tx = l->argb; ap = l->ap;
    if (!tx) return r->black;
    if (lin) {                                   /* 1/512 of a texel is rounding, not a wish for a blurred picture */
        U = (U - 0x8000 + 0x80) & ~0xFF; V = (V - 0x8000 + 0x80) & ~0xFF;
        if (!(U & 0xFF00) && !(V & 0xFF00) && !(dU & 0xFFFF) && !(dV & 0xFFFF)) lin = 0;
    } else { U += 0x40; V += 0x40; }
    u1 = U + dU * (n - 1); v1 = V + dV * (n - 1);
    if (!lin) {
        if ((U | u1 | V | v1) >= 0 && (U >> 16) < W && (u1 >> 16) < W && (V >> 16) < H && (v1 >> 16) < H) {
            if (!dV) {
                const DWORD *p = tx + (V >> 16) * ap;
                if (dU == 65536) {
                    p += U >> 16;
                    if (!noa || !r->needa) return p;
                    for (i = 0; i < n; i++) o[i] = p[i] | noa;
                    return o;
                }
                for (i = 0; i < n; i++, U += dU) o[i] = p[U >> 16] | noa;
            } else for (i = 0; i < n; i++, U += dU, V += dV) o[i] = tx[(V >> 16) * ap + (U >> 16)] | noa;
        } else for (i = 0; i < n; i++, U += dU, V += dV) {
            int x = wrapi(U >> 16, W, t->au), y = wrapi(V >> 16, H, t->av);
            o[i] = (x | y) < 0 ? t->border : tx[y * ap + x] | noa;
        }
        return o;
    }
    if (t->au == 1 && t->av == 1 && !(W & (W - 1)) && !(H & (H - 1))) { inside(tx, ap, U, V, dU, dV, W - 1, H - 1, noa, o, n); return o; }
    /* (a picture that ends at its edges - a film's, a menu's - lies inside but for the run's first and last pixels) */
    { int a0 = 0, b0 = n, a1 = 0, b1 = n; part(U, dU, W, &a0, &b0); part(V, dV, H, &a1, &b1); u1 = RX_MAX(a0, a1); v1 = RX_MIN(b0, b1); if (v1 < u1) v1 = u1; }
    if (v1 > u1) inside(tx, ap, U + dU * u1, V + dV * u1, dU, dV, -1, -1, noa, o + u1, v1 - u1);
    for (i = 0; i < n; i++) {
        int uu, vv, xa, xb, ya, yb; DWORD f, e, a, b, c, d;
        if (i == u1 && v1 > u1) { i = v1; if (i >= n) break; }
        uu = U + dU * i; vv = V + dV * i; xa = wrapi(uu >> 16, W, t->au); xb = wrapi((uu >> 16) + 1, W, t->au); ya = wrapi(vv >> 16, H, t->av); yb = wrapi((vv >> 16) + 1, H, t->av); f = (uu >> 8) & 0xFF; e = (vv >> 8) & 0xFF;
        a = (xa | ya) < 0 ? t->border : tx[ya * ap + xa] | noa; b = (xb | ya) < 0 ? t->border : tx[ya * ap + xb] | noa;
        c = (xa | yb) < 0 ? t->border : tx[yb * ap + xa] | noa; d = (xb | yb) < 0 ? t->border : tx[yb * ap + xb] | noa;
        o[i] = lerp4(lerp4(a, b, f), lerp4(c, d, f), e); if (t->au != 4 && t->av != 4) o[i] |= noa;
    }
    return o;
}
/* a length in texels of level 0, in texels of another level */
#define SCALED(v, w, W, lv) ((w) << (lv) == (W) ? (v) >> (lv) : mdiv(v, w, W))
static CP sample(RXRS *r, int s, DWORD *o, DWORD *o2, int n)
{
    const RXSTG *t = &r->s[s]; RXTEX *x = t->tex; const int k = r->at[t->set], lv = r->lv[s], frac = r->frc[s], lin = r->lin[s]; RXLEV *l, *b;
    if (!x || x->nface == 6) {
        const float *P = r->P + k, *D = r->D + k; int i;
        if (!x) return r->black;
        for (i = 0; i < n; i++) {                /* a cube: face and place from the direction, pixel by pixel */
            float a = P[0] + D[0] * i, b = P[1] + D[1] * i, c = P[2] + D[2] * i, A = a < 0 ? -a : a, B = b < 0 ? -b : b, C = c < 0 ? -c : c, u, v, m; int f; DWORD q;
            if (A >= B && A >= C) { f = a < 0; m = A; u = a < 0 ? c : -c; v = -b; }
            else if (B >= C) { f = 2 + (b < 0); m = B; u = a; v = b < 0 ? -c : c; }
            else { f = 4 + (c < 0); m = C; u = c < 0 ? -a : a; v = -b; }
            if (m <= 0) { o[i] = 0; continue; }
            m = 0.5f / m;
            o[i] = *fetch(r, t, &x->lev[f][0], rx_f2i((u * m + 0.5f) * x->lev[f][0].w * 65536.0f), rx_f2i((v * m + 0.5f) * x->lev[f][0].h * 65536.0f), 0, 0, t->mag == 2, &q, 1);
        }
        return o;
    }
    l = &x->lev[0][lv]; b = &x->lev[0][0];
#define AT(L, LV) SCALED(r->I[k], (L)->w, b->w, LV), SCALED(r->I[k + 1], (L)->h, b->h, LV), SCALED(r->J[k], (L)->w, b->w, LV), SCALED(r->J[k + 1], (L)->h, b->h, LV)
    if (frac) {
        CP p = fetch(r, t, l, AT(l, lv), lin, o, n), q = fetch(r, t, l + 1, AT(l + 1, lv + 1), lin, o2, n); int i;
        for (i = 0; i < n; i++) o[i] = lerp4(p[i], q[i], (DWORD)frac);
        return o;
    }
    return fetch(r, t, l, AT(l, lv), lin, o, n);
}

/* ---- for pixel shaders ------------------------------------------------------ */
const DWORD *rx_sample(RXRS *r, int s, int n)
{
    static DWORD b[2][RXN + 8]; int i;
    if (!r->s[s].tex) return r->black;
    { CP p = sample(r, s, b[0], b[1], n); if (p == r->black && r->s[s].tex->nface == 1) for (i = 0; i < n; i++) b[0][i] = 0; return p; }
}
void rx_sample_at(RXRS *r, int s, const int *U, const int *V, DWORD *o, int n)
{
    const RXSTG *t = &r->s[s]; RXTEX *x = t->tex; const RXLEV *b = &x->lev[0][0]; int i, k, m, u, v; DWORD q, w;
    for (i = 0; i < n; i += m) {                 /* eight neighbours share a level; how far they move along the line stands for both directions */
        m = n - i < 8 ? n - i : 8;
        if (m > 1) { u = ABSI(U[i + m - 1] - U[i]) / (m - 1); v = ABSI(V[i + m - 1] - V[i]) / (m - 1); rx_lod(r, s, u, v, u, v); } else if (!i) rx_lod(r, s, 0, 0, 0, 0);
        for (k = i; k < i + m; k++) {
            RXLEV *l = &x->lev[0][r->lv[s]]; q = *fetch(r, t, l, SCALED(U[k], l->w, b->w, r->lv[s]), SCALED(V[k], l->h, b->h, r->lv[s]), 0, 0, r->lin[s], &w, 1);
            if (r->frc[s]) { l++; q = lerp4(q, *fetch(r, t, l, SCALED(U[k], l->w, b->w, r->lv[s] + 1), SCALED(V[k], l->h, b->h, r->lv[s] + 1), 0, 0, r->lin[s], &w, 1), (DWORD)r->frc[s]); }
            o[k] = q;
        }
    }
}
DWORD rx_sample_dir(RXRS *r, int s, float a, float b, float c)
{
    const RXSTG *t = &r->s[s]; RXTEX *x = t->tex; float A = a < 0 ? -a : a, B = b < 0 ? -b : b, C = c < 0 ? -c : c, u, v, m; int f; DWORD q;
    if (!x) return 0xFF000000UL;
    if (x->nface != 6) { int U = rx_f2i(a * x->lev[0][0].w * 65536.0f), V = rx_f2i(b * x->lev[0][0].h * 65536.0f); return *fetch(r, t, &x->lev[0][0], U, V, 0, 0, t->mag == 2, &q, 1); }
    if (A >= B && A >= C) { f = a < 0; m = A; u = a < 0 ? c : -c; v = -b; } else if (B >= C) { f = 2 + (b < 0); m = B; u = a; v = b < 0 ? -c : c; } else { f = 4 + (c < 0); m = C; u = c < 0 ? -a : a; v = -b; }
    if (m <= 0) return 0;
    m = 0.5f / m; return *fetch(r, t, &x->lev[f][0], rx_f2i((u * m + 0.5f) * x->lev[f][0].w * 65536.0f), rx_f2i((v * m + 0.5f) * x->lev[f][0].h * 65536.0f), 0, 0, t->mag == 2, &q, 1);
}

/* ---- texture stages ------------------------------------------------------- */
/* is this array one value? */
static int isk(const RXRS *r, CP p, DWORD *v)
{
    if (p == r->kd) { *v = r->kdv; return 1; }
    if (p == r->ks) { *v = r->ksv; return 1; }
    if (p == r->ktf) { *v = r->ktfv; return 1; }
    if (p == r->black) { *v = 0xFF000000UL; return 1; }
    return 0;
}
static CP arg(RXRS *r, const RXSTG *t, int si, DWORD a, CP cur, CP tmp, CP tx, CP dif, CP spc, DWORD *o, int n)
{
    CP p; int i;
    switch (a & 15) {
    case 0: p = dif; break; case 2: p = tx; break; case 3: p = r->ktf; break; case 4: p = spc; break;
    case 5: p = tmp; break; case 6: p = r->kst[si]; break; default: p = cur;
    }
    (void)t;
    if (a & 0x20) { for (i = 0; i < n; i++) o[i] = (p[i] >> 24) * 0x01010101UL; p = o; }
    if (a & 0x10) { for (i = 0; i < n; i++) o[i] = ~p[i]; p = o; }
    return p;
}
#define EACH(X) for (i = 0; i < n; i++) { DWORD a = A[i], b = B[i], q = 0; int k, v; for (k = 0; k < 32; k += 8) { int x = (int)CH(a, k), y = (int)CH(b, k); v = (X); if (v > 0) q |= (DWORD)(v > 255 ? 255 : v) << k; } o[i] = q; }
static CP comb(RXRS *r, int op, CP Z0, CP A, CP B, CP cur, CP tx, CP dif, DWORD *o, int n)
{
    int i; DWORD k1; CP f;
    switch (op) {
    case 2: return A;
    case 3: return B;
    case 4:                                      /* MODULATE */
        if (isk(r, A, &k1)) { CP h = A; A = B; B = h; }
        if (isk(r, B, &k1)) {
            DWORD kr = CH(k1, 16), ka = (k1 >> 24) + 1;
            if (k1 == 0xFFFFFFFFUL) return A;
            if (kr == CH(k1, 8) && kr == (k1 & 0xFF)) {
                kr++;
                if (kr == 256) for (i = 0; i < n; i++) { DWORD a = A[i]; o[i] = (a & 0xFFFFFFUL) | (((a >> 24) * ka << 16) & 0xFF000000UL); }      /* faded only */
                else if (kr == ka) for (i = 0; i < n; i++) { DWORD a = A[i]; o[i] = MULRB(a, kr) | (((a >> 8) & RB) * kr & 0xFF00FF00UL); }
                else for (i = 0; i < n; i++) { DWORD a = A[i]; o[i] = MULRB(a, kr) | (((a & 0xFF00) * kr >> 8) & 0xFF00) | (((a >> 24) * ka << 16) & 0xFF000000UL); }
                return o;
            }
        }
        for (i = 0; i < n; i++) o[i] = mul4(A[i], B[i]);
        return o;
    case 5: EACH((x * (y + 1) >> 8) * 2) return o;
    case 6: EACH((x * (y + 1) >> 8) * 4) return o;
    case 7: for (i = 0; i < n; i++) o[i] = adds(A[i], B[i]); return o;
    case 8: EACH(x + y - 128) return o;
    case 9: EACH((x + y - 128) * 2) return o;
    case 10: EACH(x - y) return o;
    case 11: EACH(x + y - (x * (y + 1) >> 8)) return o;
    case 12: case 13: case 14: case 16:          /* BLEND...ALPHA: argument 1 by the alpha, argument 2 by the rest */
        f = op == 12 ? dif : op == 13 ? tx : op == 14 ? r->ktf : cur;
        for (i = 0; i < n; i++) { DWORD al = f[i] >> 24; o[i] = lerp4(B[i], A[i], al + (al >> 7)); }
        return o;
    case 15: for (i = 0; i < n; i++) { DWORD al = 255 - (tx[i] >> 24); al += al >> 7; o[i] = adds(A[i], MULRB(B[i], al) | (((B[i] >> 8) & RB) * al & 0xFF00FF00UL)); } return o;
    case 18: EACH(x + ((int)(a >> 24) * (y + 1) >> 8)) return o;
    case 19: EACH((x * (y + 1) >> 8) + (int)(a >> 24)) return o;
    case 20: EACH(x + ((255 - (int)(a >> 24)) * (y + 1) >> 8)) return o;
    case 21: EACH(((255 - x) * (y + 1) >> 8) + (int)(a >> 24)) return o;
    case 24:                                     /* DOTPRODUCT3, signed values around 128 */
        for (i = 0; i < n; i++) {
            DWORD a = A[i], b = B[i]; int v = ((int)CH(a, 16) - 128) * ((int)CH(b, 16) - 128) + ((int)CH(a, 8) - 128) * ((int)CH(b, 8) - 128) + ((int)(a & 0xFF) - 128) * ((int)(b & 0xFF) - 128);
            v >>= 6; o[i] = (DWORD)(v < 0 ? 0 : v > 255 ? 255 : v) * 0x01010101UL;
        }
        return o;
    case 25: EACH((int)CH(Z0[i], k) + (x * (y + 1) >> 8)) return o;
    case 26: EACH(((int)CH(Z0[i], k) * (x + 1) >> 8) + ((255 - (int)CH(Z0[i], k)) * (y + 1) >> 8)) return o;
    default: return cur;
    }
}

/* ---- depth and stencil ----------------------------------------------------- */
#define ZZ(z) ((DWORD)hi32(z) << 1 & 0xFFFFFF00UL)              /* as the depth buffer has it: 24 bits above the stencil's 8 */
#define ZLOOP(C) for (i = 0; i < n; i++, z += dz) { DWORD zz = ZZ(z), zo = zb[i] & 0xFFFFFF00UL; if (C) { m[i] = 1; c++; if (w) zb[i] = zz | (zb[i] & 0xFF); } else m[i] = 0; } break
static int ztest(RXRS *r, DWORD *zb, BYTE *m, int n, int w)
{
    __int64 z = r->Z; const __int64 dz = r->dZ; int i, c = 0;
    switch (r->zfunc) {
    case 1: return 0;
    case 2: ZLOOP(zz < zo); case 3: ZLOOP(zz == zo); case 4: ZLOOP(zz <= zo); case 5: ZLOOP(zz > zo); case 6: ZLOOP(zz != zo); case 7: ZLOOP(zz >= zo);
    default: ZLOOP(1 | zo);
    }
    return c;
}
static void zput(RXRS *r, DWORD *zb, const BYTE *m, int n)
{
    __int64 z = r->Z; const __int64 dz = r->dZ; int i;
    for (i = 0; i < n; i++, z += dz) if (!m || m[i]) zb[i] = ZZ(z) | (zb[i] & 0xFF);
}
static int cmpf(int f, DWORD a, DWORD b)
{
    switch (f) { case 1: return 0; case 2: return a < b; case 3: return a == b; case 4: return a <= b; case 5: return a > b; case 6: return a != b; case 7: return a >= b; default: return 1; }
}
static BYTE sop(int op, BYTE v, int ref)
{
    switch (op) {
    case 2: return 0; case 3: return (BYTE)ref; case 4: return (BYTE)(v < 255 ? v + 1 : 255); case 5: return (BYTE)(v ? v - 1 : 0);
    case 6: return (BYTE)~v; case 7: return (BYTE)(v + 1); case 8: return (BYTE)(v - 1); default: return v;
    }
}
static int ztest_stencil(RXRS *r, DWORD *zb, BYTE *m, int have, int n)
{
    __int64 z = r->Z; const __int64 dz = r->dZ; int i, c = 0; const RXSTC *s = &r->st[r->twoside && r->back];
    for (i = 0; i < n; i++, z += dz) {
        DWORD zz = ZZ(z), zo = zb[i] & 0xFFFFFF00UL; BYTE v = (BYTE)zb[i], nv; int ok = 0;
        if (have && !m[i]) continue;
        if (!cmpf(s->func, s->ref & s->mask, v & s->mask)) nv = sop(s->fail, v, s->ref);
        else if (r->ztest && !cmpf(r->zfunc, zz, zo)) nv = sop(s->zfail, v, s->ref);
        else { nv = sop(s->pass, v, s->ref); ok = 1; }
        nv = (BYTE)((v & ~s->wmask) | (nv & s->wmask));
        zb[i] = (ok && r->zwrite ? zz : zo) | nv;
        m[i] = (BYTE)ok; c += ok;
    }
    return c;
}

/* ---- blending and output ----------------------------------------------------- */
static DWORD factor(const RXRS *r, int f, DWORD s, DWORD d)
{
    DWORD a;
    switch (f) {
    case 1: return 0; case 2: return 0xFFFFFFFFUL; case 3: return s; case 4: return ~s;
    case 5: case 12: return (s >> 24) * 0x01010101UL; case 6: return (255 - (s >> 24)) * 0x01010101UL;
    case 7: return (d >> 24) * 0x01010101UL; case 8: return (255 - (d >> 24)) * 0x01010101UL;
    case 9: return d; case 10: return ~d;
    case 11: a = RX_MIN(s >> 24, 255 - (d >> 24)); return a * 0x010101UL | 0xFF000000UL;
    case 13: return (255 - (s >> 24)) * 0x01010101UL;
    case 14: return r->bfac; case 15: return ~r->bfac; default: return 0xFFFFFFFFUL;
    }
}
static DWORD bop(int op, DWORD s, DWORD d, DWORD fs, DWORD fd)
{
    DWORD o = 0; int k;
    switch (op) {
    case 2: return subs(mul4(s, fs), mul4(d, fd));
    case 3: return subs(mul4(d, fd), mul4(s, fs));
    case 4: for (k = 0; k < 32; k += 8) o |= RX_MIN(CH(s, k), CH(d, k)) << k; return o;
    case 5: for (k = 0; k < 32; k += 8) o |= RX_MAX(CH(s, k), CH(d, k)) << k; return o;
    default: return adds(mul4(s, fs), mul4(d, fd));
    }
}
#define EACHPX(X) if (m) { for (i = 0; i < n; i++) if (m[i]) { X } } else { for (i = 0; i < n; i++) { X } }
static void out32(const RXRS *r, DWORD *d, CP c, const BYTE *m, int n)
{
    int i; DWORD s, a, q, b, e, v;
    switch (r->blend) {
    case 0:
        if (r->cwm == 0xFFFFFFFFUL) { if (!m) { if (d != c) memmove(d, c, n * 4); } else for (i = 0; i < n; i++) if (m[i]) d[i] = c[i]; }
        else EACHPX(d[i] = (c[i] & r->cwm) | (d[i] & ~r->cwm);)
        return;
    case 1:                                      /* source over */
        EACHPX(s = c[i]; a = s >> 24;
            if (a == 255) d[i] = s;
            else if (a) {
                q = d[i]; a += a >> 7; b = 256 - a;
                d[i] = (((s & RB) * a + (q & RB) * b) >> 8 & RB) | ((((s >> 8) & RB) * a + ((q >> 8) & RB) * b) & 0xFF00FF00UL);
            })
        return;
    case 2: EACHPX(d[i] = adds(d[i], c[i]);) return;
    case 3: EACHPX(s = c[i]; a = s >> 24; if (a) { a += a >> 7; d[i] = adds(d[i], MULRB(s, a) | (((s >> 8) & RB) * a & 0xFF00FF00UL)); }) return;
    case 4: EACHPX(s = c[i]; a = 255 - (s >> 24); if (!a) d[i] = s; else { q = d[i]; a += a >> 7; d[i] = adds(s, MULRB(q, a) | (((q >> 8) & RB) * a & 0xFF00FF00UL)); }) return;
    case 5: EACHPX(d[i] = mul4(d[i], c[i]);) return;
    case 6: EACHPX(d[i] = mul4(d[i], ~c[i]);) return;
    case 8: return;                              /* leaves the target as it is */
    case 10: {                                   /* source over, the alpha by itself: the source's, the old one, or both together */
        int k = r->dba == 1 ? 0 : r->sba == 1 ? 1 : 2;
        EACHPX(s = c[i]; a = s >> 24; q = d[i];
            e = k == 0 ? a : k == 1 ? q >> 24 : a + ((q >> 24) * (256 - a - (a >> 7)) >> 8);
            if (a == 255) v = s & 0xFFFFFFUL;
            else if (a) { a += a >> 7; b = 256 - a; v = (((s & RB) * a + (q & RB) * b) >> 8 & RB) | (((s & 0xFF00) * a + (q & 0xFF00) * b) >> 8 & 0xFF00); }
            else v = q & 0xFFFFFFUL;
            d[i] = v | (e << 24);)
        return; }
    default:
        EACHPX(s = c[i]; q = d[i]; e = r->rtnoa ? q | 0xFF000000UL : q; v = bop(r->bop, s, e, factor(r, r->sb, s, e), factor(r, r->db, s, e));
            if (r->bopa) v = (v & 0xFFFFFFUL) | (bop(r->bopa, s, e, factor(r, r->sba, s, e), factor(r, r->dba, s, e)) & 0xFF000000UL);
            d[i] = (v & r->cwm) | (q & ~r->cwm);)
    }
}

/* occlusion queries: how many are open, and the pixels drawn since the start */
int rx_counting; DWORD rx_drawn;
/* ---- a run ---------------------------------------------------------------- */
float rx_fogf(const RXRS *r, float w)            /* 0 all fog .. 1 none, at depth w */
{
    float f;
    if (r->fogm == 3) f = (r->fe - w) * r->fd;                /* linear; fd = 1/(end - start) here */
    else { double e = (double)w * r->fd; if (r->fogm == 2) e *= e; f = (float)exp(-e); }
    return f < 0 ? 0 : f > 1 ? 1 : f;
}
static void ramp(const int *P, const int *D, DWORD *o, int n)         /* four channels b g r a, 0..255 in 16.16 */
{
    int b = P[0] + 0x8000, g = P[1] + 0x8000, r = P[2] + 0x8000, a = P[3] + 0x8000, i; const int db = D[0], dg = D[1], dr = D[2], da = D[3];
    for (i = 0; i < n; i++, b += db, g += dg, r += dr, a += da)
        o[i] = ((DWORD)b >> 16 & 0xFF) | ((DWORD)g >> 8 & 0xFF00) | ((DWORD)r & 0xFF0000UL) | ((DWORD)a << 8 & 0xFF000000UL);
}
void rx_pix(RXRS *r, int y, int x, int n)
{
    DWORD *zb = r->zb && (r->ztest || r->stencil || r->zwrite) ? (DWORD *)(r->zb->bits + y * r->zb->pitch) + x : NULL; BYTE *m = NULL;
    CP dif, spc = NULL, cur, tmp, res; DWORD *B0 = r->bufs[0], *Ba = r->bufs[1], *Bb = r->bufs[2], *Bc = r->bufs[3], *Bt; int i, s, c, late = 0;
    if (zb && !r->stencil) {
        late = (r->atest || r->ckey || r->ps) && r->zwrite;
        c = ztest(r, zb, r->m, n, r->zwrite && !late);
        if (!c) return;
        if (c < n) m = r->m;
    }
    if (r->dk) { if (r->kdn < n) { fillk(r->kd, r->kdv, n); r->kdn = n; } dif = r->kd; }
    else { Bt = r->bufs[4]; ramp(r->I + r->ad, r->J + r->ad, Bt, n); dif = Bt; }
    if (r->as >= 0 || r->sk) {
        if (r->sk) { if (r->ksn < n) { fillk(r->ks, r->ksv, n); r->ksn = n; } spc = r->ks; }
        else { int p[4], d[4]; memcpy(p, r->I + r->as, 12); memcpy(d, r->J + r->as, 12); p[3] = 0; d[3] = 0; Bt = r->bufs[5]; ramp(p, d, Bt, n); spc = Bt; }
    }
    cur = dif; tmp = r->black;
    if (r->ps) {
        BYTE *w = r->m; int gone; if (!m) memset(w, 1, n);
        cur = rx_ps_run(r, r->ps, dif, spc ? spc : r->black, n, w, &gone);
        if (gone) { for (i = 0, c = 0; i < n; i++) c += w[i] != 0; if (!c) return; m = w; }
    } else for (s = 0; s < r->nst; s++) {
        const RXSTG *t = &r->s[s]; CP tx = r->black, a0, a1, a2, col, al; DWORD *o = r->bufs[8 + s * 2];
        if (t->use) tx = sample(r, s, r->bufs[6], r->bufs[7], n);
        if (t->ckey && t->use) {                 /* holes of a colour key: whatever comes later, these pixels stay as they are */
            BYTE *w = r->m;
            for (i = 0, c = 0; i < n; i++) { int ok = tx[i] >> 31 && !(m && !m[i]); w[i] = (BYTE)ok; c += ok; }
            if (!c) return;
            m = c < n ? w : NULL;
        }
        a1 = arg(r, t, s, t->ca[1], cur, tmp, tx, dif, spc ? spc : r->black, Ba, n);
        a2 = t->cop == 2 ? a1 : arg(r, t, s, t->ca[2], cur, tmp, tx, dif, spc ? spc : r->black, Bb, n);
        a0 = t->cop >= 25 ? arg(r, t, s, t->ca[0], cur, tmp, tx, dif, spc ? spc : r->black, Bc, n) : a1;
        col = comb(r, t->cop, a0, a1, a2, cur, tx, dif, o, n);
        if (t->same || t->cop == 24) res = col;
        else {
            a1 = arg(r, t, s, t->aa[1], cur, tmp, tx, dif, spc ? spc : r->black, Ba, n);
            a2 = t->aop == 2 ? a1 : arg(r, t, s, t->aa[2], cur, tmp, tx, dif, spc ? spc : r->black, Bb, n);
            a0 = t->aop >= 25 ? arg(r, t, s, t->aa[0], cur, tmp, tx, dif, spc ? spc : r->black, Bc, n) : a1;
            al = t->aop <= 1 ? cur : comb(r, t->aop, a0, a1, a2, cur, tx, dif, B0, n);
            if (al == col) res = col;
            else { DWORD *w = r->bufs[9 + s * 2 > 23 ? 23 : 9 + s * 2]; for (i = 0; i < n; i++) w[i] = (col[i] & 0xFFFFFFUL) | (al[i] & 0xFF000000UL); res = w; }
        }
        if (res == r->bufs[6]) { memcpy(o, res, n * 4); res = o; }        /* (the next stage's texture goes there) */
        if (t->temp) tmp = res; else cur = res;
    }
    if (r->spec && spc && !r->ps) { if (!(r->sk && !(r->ksv & 0xFFFFFFUL))) { for (i = 0; i < n; i++) B0[i] = adds(cur[i], spc[i] & 0xFFFFFFUL); cur = B0; } }
    if (r->fog) {
        const int k = r->fog == 1 ? r->af : RX_FOGAT; int f = r->I[k]; const int df = r->J[k]; const DWORD fc = r->fogc;
        if (!(f >= 0xFF8000 && f + df * (n - 1) >= 0xFF8000)) {
            for (i = 0; i < n; i++, f += df) { DWORD v = (DWORD)(f < 0 ? 0 : f > 0xFFFFFF ? 256 : f >> 16), p = cur[i]; B0[i] = (lerp4(fc, p, v) & 0xFFFFFFUL) | (p & 0xFF000000UL); }
            cur = B0;
        }
    }
    if (r->atest) {
        DWORD ref = (DWORD)r->aref; int f = r->atest; BYTE *w = r->m;
        if (f == 1) return;
        if (f != 8) {
            for (i = 0, c = 0; i < n; i++) {
                DWORD a = cur[i] >> 24; int ok = f == 5 ? a > ref : f == 7 ? a >= ref : cmpf(f, a, ref);
                if (m && !m[i]) ok = 0;
                w[i] = (BYTE)ok; c += ok;
            }
            if (!c) return;
            m = c < n ? w : NULL;
        }
    }
    if (late) zput(r, zb, m, n);
    if (zb && r->stencil) {
        if (m == NULL) c = ztest_stencil(r, zb, r->m, 0, n); else c = ztest_stencil(r, zb, r->m, 1, n);
        if (!c) return;
        m = c < n ? r->m : NULL;
    }
    if (rx_counting) { if (!m) rx_drawn += (DWORD)n; else for (i = 0; i < n; i++) rx_drawn += m[i] != 0; }
    if (!r->rt || r->blend == 8) return;
    if (r->rt32) out32(r, (DWORD *)(r->rt->bits + y * r->rt->pitch) + x, cur, m, n);
    else {                                       /* other formats: through A8R8G8B8 */
        const RXFMT *f = rx_fmt(r->rt->fmt); int bs = f->bits / 8; BYTE *d = r->rt->bits + y * r->rt->pitch + x * bs, *q = (BYTE *)Bb;
        if (r->blend || r->cwm != 0xFFFFFFFFUL) { rx_to32(r->rt->fmt, d, Ba, n, NULL); out32(r, Ba, cur, m, n); cur = Ba; }
        if (!m) rx_from32(r->rt->fmt, cur, d, n);
        else { rx_from32(r->rt->fmt, cur, q, n); if (bs == 2) { for (i = 0; i < n; i++) if (m[i]) ((WORD *)d)[i] = ((WORD *)q)[i]; } else for (i = 0; i < n; i++) if (m[i]) memcpy(d + i * bs, q + i * bs, bs); }
    }
}
/* Depth is a plane of whole numbers with 63 bits, the same for every way a
 * triangle can be drawn: what a pixel gets depends on the three corners alone.
 * (A second layer over the same triangle passes "less or equal" only if its
 * depths come out equal to the last bit.) */
static void zplane(RXRS *r, const RXGEO *g, int za, int zb, int zc, float slope)
{
    int v1 = zb - za, v2 = zc - za, e, s, n, k, lo = RX_MIN(za, RX_MIN(zb, zc)), hi = RX_MAX(za, RX_MAX(zb, zc)); float bias = r->zbias; __int64 x = 0, y = 0;
    if ((v1 | v2) && !g->thin) {
        k = bsr((DWORD)(ABSI(v1) | ABSI(v2))) + 1 + g->bits + 1 - 31; s = k > 0 ? k : 0;          /* so that v * y - v * y fits */
        if (s < 23 - g->lz) s = 23 - g->lz;
        e = 86 - g->lz - s - 32;
        n = crss(v1, g->y2, v2, g->y1, s); x = e >= 0 ? shiq(n, g->ir, e) : shlq(n, g->ir, -e);
        n = crss(v2, g->x1, v1, g->x2, s); y = e >= 0 ? shiq(n, g->ir, e) : shlq(n, g->ir, -e);
    }
    if (slope != 0) { int a = hi32(x), b = hi32(y); a = ABSI(a); b = ABSI(b); bias += slope * (float)(RX_MAX(a, b) * (1.0 / RX_ZSCALE)); }
    if (bias != 0) {                             /* (what would leave 0..1 stays inside) */
        n = bias >= 1 ? 2147483391 : bias <= -1 ? -2147483391 : rx_f2i(bias * RX_ZSCALE);
        if (n < -lo) n = -lo; else if (n > 2147483391 - hi) n = 2147483391 - hi;
        za += n;
    }
    r->zx = x; r->zy = y; n = g->ax >> 8; k = g->ay >> 8;
    r->zc = up32(za) - (n < 0 ? -mulq(x, (DWORD)-n) : mulq(x, (DWORD)n)) - (k < 0 ? -mulq(y, (DWORD)-k) : mulq(y, (DWORD)k)) - mulq(x >> 8, (DWORD)(g->ax & 255)) - mulq(y >> 8, (DWORD)(g->ay & 255));
}
static void zflat(RXRS *r, float z)              /* one depth for all */
{
    z += r->zbias; r->zx = r->zy = 0; r->zc = r->Z = up32(z > 0 ? z < 1 ? rx_f2i(z * RX_ZSCALE) : 2147483391 : 0); r->dZ = 0; r->fz = z; r->fdz = 0;
}
#define ZFLOAT(v) ((float)(hi32(v) * (1.0 / RX_ZSCALE)))
static void divide(const RXRS *r, const float *A, float *P)          /* projected textures */
{
    int i;
    for (i = 0; i < r->nused; i++) if (r->proj[r->used[i]]) {
        int j = r->at[r->used[i]]; float q = A[j + 2]; q = q > 1e-20f || q < -1e-20f ? 1.0f / q : 0;
        P[j] = A[j] * q; P[j + 1] = A[j + 1] * q;
    }
}
/* The plain cases, which 2D games are made of: an area in one colour, a
 * picture 1:1, a picture faded or tinted by one colour - put into a 32-bit
 * target as it is or by its alpha (alpha test for "not empty" included).
 * A whole row at once, straight from the texture.  0: not one of them. */
static int rowkind(RXLEV *l, int y)
{
    BYTE k;
    if (l->noa) return 1;
    if (!l->rows && (l->rows = (BYTE *)rx_alloc(l->h)) == NULL) return 3;
    k = l->rows[y];
    if (!k) {
        const DWORD *p = l->argb + y * l->ap; DWORD all = 0xFFFFFFFFUL, any = 0; int i;
        for (i = 0; i < l->w; i++) { all &= p[i]; any |= p[i]; }
        l->rows[y] = k = (BYTE)(all >> 24 == 255 ? 1 : any >> 24 == 0 ? 2 : 3);
    }
    return k;
}
#define OVER(D, S, A) { DWORD a_ = (A), b_, s_ = (S), q_ = (D); a_ += a_ >> 7; b_ = 256 - a_; \
    (D) = (((s_ & RB) * a_ + (q_ & RB) * b_) >> 8 & RB) | ((((s_ >> 8) & RB) * a_ + ((q_ >> 8) & RB) * b_) & 0xFF00FF00UL); }
static int fastrow(RXRS *r, int y, int x, int n)
{
    DWORD *d = (DWORD *)(r->rt->bits + y * r->rt->pitch) + x, c = r->kdv; int i;
    if (r->fast == 1) {
        DWORD a = c >> 24;
        if (r->blend > 1) return 0;
        if (!r->blend || a == 255) for (i = 0; i < n; i++) d[i] = c;
        else if (a) for (i = 0; i < n; i++) OVER(d[i], c, a)
        return 1;
    } else {
        const RXSTG *t = &r->s[0]; RXLEV *l = &t->tex->lev[0][0]; const float *P = r->P + r->at[t->set], *D = r->D + r->at[t->set]; const DWORD *p; int U, V, k;
        if (D[0] * l->w < 0.99999f || D[0] * l->w > 1.00001f || D[1] > 1e-7f || D[1] < -1e-7f) return 0;
        rx_lev_texels(l, t->tex->pal); if (!l->argb) return 0;
        if (P[0] < -1.0f || P[0] > 2.0f || P[1] < -1.0f || P[1] > 2.0f) return 0;
        U = rx_f2i(P[0] * l->w * 65536.0f); V = rx_f2i(P[1] * l->h * 65536.0f);
        if (t->mag == 2) {                       /* filtered: only when it falls on the texels (as fetch() decides) */
            U = U - 0x8000 + 0x80; V = V - 0x8000 + 0x80;
            if ((U & 0xFF00) || (V & 0xFF00)) return 0;
        } else { U += 0x40; V += 0x40; }
        if (U < 0 || V < 0) return 0;
        U >>= 16; V >>= 16;
        if (V >= l->h || U + n > l->w) return 0;
        p = l->argb + V * l->ap + U;
        if (r->blend > 1) {                      /* light added, multiplied (a fade over the whole screen) ... */
            DWORD kr = CH(c, 16) + 1, kg = CH(c, 8) + 1, kb = (c & 0xFF) + 1, ka = (c >> 24) + 1, noa = l->noa ? 0xFF000000UL : 0, keep = r->rtnoa ? 0xFFFFFFUL : 0xFFFFFFFFUL; int white = r->fast == 2 || c == 0xFFFFFFFFUL, pale = !(~c & 0xFFFFFFUL), test = r->atest && r->atest != 8;
#define EACHS(X) for (i = 0; i < n; i++) { DWORD s = p[i] | noa, a; \
                if (!white) { if (pale) s = (s & 0xFFFFFFUL) | (((s >> 24) * ka << 16) & 0xFF000000UL); else s = ((s & 0xFF0000UL) * kr >> 8 & 0xFF0000UL) | ((s & 0xFF00) * kg >> 8 & 0xFF00) | ((s & 0xFF) * kb >> 8) | (((s >> 24) * ka << 16) & 0xFF000000UL); } \
                a = s >> 24; if (!a && test) continue; X }
            switch (r->blend) {
            case 2: EACHS(if (s & keep) d[i] = adds(d[i], s);) return 1;
            case 3: EACHS(if (a) { a += a >> 7; d[i] = adds(d[i], MULRB(s, a) | (((s >> 8) & RB) * a & 0xFF00FF00UL)); }) return 1;
            case 4: EACHS(a = 255 - a; if (!a) d[i] = s; else { DWORD q = d[i]; a += a >> 7; d[i] = adds(s, MULRB(q, a) | (((q >> 8) & RB) * a & 0xFF00FF00UL)); }) return 1;
            case 5: EACHS(if ((s & keep) != keep) d[i] = mul4(d[i], s);) return 1;
            case 6: EACHS(if (s & keep) d[i] = mul4(d[i], ~s);) return 1;
            }
            return 0;
        }
        k = rowkind(l, V); if (k == 2 && r->blend) return 1;
        if (r->fast == 2 || c == 0xFFFFFFFFUL) {
            if (!r->blend || k == 1) {
                if (l->noa && !r->rtnoa) for (i = 0; i < n; i++) d[i] = p[i] | 0xFF000000UL; else memcpy(d, p, n * 4);
            } else for (i = 0; i < n; i++) { DWORD s = p[i], a = s >> 24; if (a == 255) d[i] = s; else if (a) OVER(d[i], s, a) }
            return 1;
        }
        if (!(~c & 0xFFFFFFUL) && r->blend) {    /* faded */
            DWORD ka = (c >> 24) + 1;
            if (ka == 1) return 1;
            if (k == 1) { ka--; for (i = 0; i < n; i++) OVER(d[i], p[i], ka) }
            else for (i = 0; i < n; i++) { DWORD s = p[i], a = (s >> 24) * ka >> 8; if (a) OVER(d[i], (s & 0xFFFFFFUL) | (a << 24), a) }
            return 1;
        }
        {   /* tinted */
            DWORD kr = CH(c, 16) + 1, kg = CH(c, 8) + 1, kb = (c & 0xFF) + 1, ka = (c >> 24) + 1, noa = l->noa ? 0xFF000000UL : 0;
            for (i = 0; i < n; i++) {
                DWORD s = p[i] | noa, a = (s >> 24) * ka >> 8;
                if (!a && r->blend) continue;
                s = ((s & 0xFF0000UL) * kr >> 8 & 0xFF0000UL) | ((s & 0xFF00) * kg >> 8 & 0xFF00) | ((s & 0xFF) * kb >> 8) | (a << 24);
                if (!r->blend || a == 255) d[i] = s; else OVER(d[i], s, a)
            }
        }
        return 1;
    }
}
/* what rx_pix() wants of n pixels, from P, D, ux, uy, fw, fz */
static void whole(RXRS *r, int n)
{
    int i, k; const int na = r->nact, *act = r->act;
    for (i = 0; i < na; i++) { k = act[i]; if (k >= r->ta) continue; r->I[k] = rx_f2i(r->P[k] * r->mul[k]); r->J[k] = rx_f2i(r->D[k] * r->mul[k]); }
    for (i = 0; i < r->nst; i++) if (r->s[i].use && r->s[i].tex->nface == 1) {
        const RXSTG *t = &r->s[i]; const RXLEV *l = &t->tex->lev[0][0]; k = r->at[t->set];
        r->I[k] = rx_f2i(reduce(r->P[k], t->au, l->w) * r->mul[k]); r->I[k + 1] = rx_f2i(reduce(r->P[k + 1], t->av, l->h) * r->mul[k + 1]); r->J[k] = rx_f2i(r->D[k] * r->mul[k]); r->J[k + 1] = rx_f2i(r->D[k + 1] * r->mul[k + 1]);
        if (r->lod) rx_lod(r, i, r->J[k], r->J[k + 1], rx_f2i(r->ux[t->set] * r->mul[k]), rx_f2i(r->uy[t->set] * r->mul[k + 1])); else rx_lod(r, i, 0, 0, 0, 0);
    }
    if (r->fog > 1) {
        float a = r->fog == 2 ? r->fw : r->fz, b = r->fog == 2 ? r->fdw : r->fdz; int f = rx_f2i(rx_fogf(r, a) * 16777216.0f);
        r->I[RX_FOGAT] = f; r->J[RX_FOGAT] = n > 1 ? (rx_f2i(rx_fogf(r, a + b * (n - 1)) * 16777216.0f) - f) / (n - 1) : 0;
    }
}
/* n pixels of the current triangle from (x, y), with floating point: upright
 * rectangles, projected textures and cube maps; the rest goes to dxfix.c.
 * Only values that change in this triangle are followed (act). */
static void span(RXRS *r, int y, int x, int n)
{
    float fx = (float)x - r->x0, fy = (float)y - r->y0, A[RX_MAXAT], w; int k, i, j, m; const int na = r->nact, *act = r->act; const RXGR *g = r->g;
    const int zfog = r->fog == 3;
    r->Z = r->zc + mulq(r->zy, (DWORD)y) + mulq(r->zx, (DWORD)x); r->dZ = r->zx; if (zfog) r->fdz = ZFLOAT(r->zx);
    for (i = 0; i < na; i++) { k = act[i]; A[k] = g[k].v + fx * g[k].dx + fy * g[k].dy; }
    if (!r->persp) {                             /* the same depth everywhere: straight lines all the way */
        w = r->w;
        if (w != 1.0f) for (i = 0; i < na; i++) { k = act[i]; r->P[k] = A[k] * w; r->D[k] = g[k].dx * w; }
        else for (i = 0; i < na; i++) { k = act[i]; r->P[k] = A[k]; r->D[k] = g[k].dx; }
        if (r->lod) for (i = 0; i < r->nused; i++) { int s = r->used[i]; j = r->at[s]; r->ux[s] = g[j].dy * w; r->uy[s] = g[j + 1].dy * w; }
        r->fw = w; r->fdw = 0;
        if (r->fast && r->dk && fastrow(r, y, x, n)) return;
        while (n > 0) {
            m = r->ps ? 64 : RXN; if (m > n) m = n; if (zfog) r->fz = ZFLOAT(r->Z);          /* (a shader's registers hold 64 pixels) */
            whole(r, m); rx_pix(r, y, x, m);
            x += m; n -= m; if (n <= 0) break;
            r->Z += mulq(r->dZ, (DWORD)m);
            for (i = 0; i < na; i++) { k = act[i]; r->P[k] += m * r->D[k]; }
        }
        return;
    }
    A[1] = g[1].v + fx * g[1].dx + fy * g[1].dy;
    w = A[1] > 1e-20f ? 1.0f / A[1] : 1e20f;
    for (i = 0; i < na; i++) { k = act[i]; r->P[k] = A[k] * w; }
    if (r->anyproj) divide(r, A, r->P);
    while (n > 0) {
        float N[RX_MAXAT], w1, q;
        m = n < 16 ? n : 16; q = g_rcp[m];
        A[1] += m * g[1].dx; w1 = A[1] > 1e-20f ? 1.0f / A[1] : 1e20f;
        for (i = 0; i < na; i++) { k = act[i]; A[k] += m * g[k].dx; N[k] = A[k] * w1; }
        if (r->anyproj) divide(r, A, N);
        for (i = 0; i < na; i++) { k = act[i]; r->D[k] = (N[k] - r->P[k]) * q; }
        if (r->lod) for (i = 0; i < r->nused; i++) {         /* down the screen: for the mip level */
            int s = r->used[i]; j = r->at[s];
            r->ux[s] = (g[j].dy - r->P[j] * g[1].dy) * w; r->uy[s] = (g[j + 1].dy - r->P[j + 1] * g[1].dy) * w;
        }
        r->fw = w; if (r->fog == 2) r->fdw = (w1 - w) * q; else if (zfog) r->fz = ZFLOAT(r->Z);
        whole(r, m); rx_pix(r, y, x, m);
        x += m; n -= m; w = w1; r->Z += mulq(r->dZ, (DWORD)m);
        for (i = 0; i < na; i++) { k = act[i]; r->P[k] = N[k]; }
    }
}

/* ---- triangles -------------------------------------------------------------- */
static void edge(const RXV *a, const RXV *b, int y, int *X, int *dX)    /* a above b: x (16.16) on line y, and per line */
{
    int h = b->Y - a->Y, w = (b->X - a->X) << 8;
    *X = (a->X << 8) + mdiv(w, (y << 8) - a->Y, h); *dX = h > 256 ? mdiv(w, 256, h) : 0;      /* (one that is not higher than a line crosses one line at most) */
}
static int ceili(float f) { int i = rx_f2i(f); return (float)i < f ? i + 1 : i; }
/* the shape of a triangle, for planes in whole numbers */
static void shape(RXGEO *g, const RXV *a, int x1, int y1, int x2, int y2, __int64 det)
{
    int h;
    if (det < 0) { det = -det; x1 = -x1; y1 = -y1; x2 = -x2; y2 = -y2; }
    g->x1 = x1; g->y1 = y1; g->x2 = x2; g->y2 = y2; g->ax = a->X; g->ay = a->Y; g->det = det;
    g->bits = bsr((DWORD)(ABSI(x1) | ABSI(y1) | ABSI(x2) | ABSI(y2))) + 1;
    h = hi32(det); g->lz = h ? 31 - bsr((DWORD)h) : 63 - bsr((DWORD)det);
    g->ir = (int)rcp62(h ? norm(det, g->lz) : (DWORD)det << (g->lz - 32));        /* 1 / det = ir * 2^(lz - 94) */
    g->s = g->bits + 1; g->sh = 86 - g->lz - g->s;
    g->thin = g->sh < g->bits + 9;               /* thinner than a four thousandth of its length: one value for all of it */
}
static void constants(RXRS *r, DWORD d, DWORD s)
{
    if (r->dk && (d != r->kdv)) { r->kdv = d; r->kdn = 0; }
    if (r->sk && (s != r->ksv)) { r->ksv = s; r->ksn = 0; }
}
/* how everything changes along x and y; 2: the way of dxfix.c, 1: the general one */
static int setup(RXRS *r, const RXV *a, const RXV *b, const RXV *c)
{
    RXGEO g; float k, x1, y1, x2, y2; int j, n; const int bx = b->X - a->X, by = b->Y - a->Y, cx = c->X - a->X, cy = c->Y - a->Y; __int64 det = cros(bx, cy, cx, by);
    shape(&g, a, bx, by, cx, cy, det); zplane(r, &g, a->Z, b->Z, c->Z, r->zslope);
    r->dk = r->ad < 0 || r->flat || (a->dc == b->dc && b->dc == c->dc); r->sk = r->as >= 0 && (r->flat || (a->sc == b->sc && b->sc == c->sc));
    constants(r, a->dc, a->sc);
    r->nact = 0;
    for (j = 2; j < r->na; j++) {
        if ((j >= r->ad && j < r->ad + 4 && r->dk) || (r->as >= 0 && j >= r->as && j < r->as + 3 && r->sk)) continue;          /* one colour */
        r->act[r->nact++] = j;
    }
    if (r->whole && rx_fix_tri(r, a, b, c, &g)) return 2;
    r->persp = r->anyproj || !(a->q == b->q && b->q == c->q); r->w = a->q != 0 ? 1.0f / a->q : 1.0f;
    k = (float)(256.0 / q2d(det)); x1 = bx * k; y1 = by * k; x2 = cx * k; y2 = cy * k; r->x0 = a->X * (1.0f / 256.0f); r->y0 = a->Y * (1.0f / 256.0f);
    for (n = -1; n < r->nact; n++) {             /* 1 / w, then the rest */
        int i; float p, v1, v2; j = n < 0 ? 1 : r->act[n]; i = r->al[j]; p = ((const float *)a)[i]; v1 = ((const float *)b)[i]; v2 = ((const float *)c)[i];
        if (n >= 0 && (r->persp || a->q != 1.0f)) { p *= a->q; v1 *= b->q; v2 *= c->q; }
        v1 -= p; v2 -= p;
        r->g[j].v = p; r->g[j].dx = v1 * y2 - v2 * y1; r->g[j].dy = v2 * x1 - v1 * x2;
    }
    return 1;
}
void rx_tri(RXRS *r, const RXV *a, const RXV *b, const RXV *c)
{
    const RXV *t = a, *m = b, *u = c, *h; int ys, ym, ye, y, XL, XR, dL, dR, X, dX, right, how = 0; __int64 det = cros(b->X - a->X, c->Y - a->Y, c->X - a->X, b->Y - a->Y);
    if (det == 0) return;
    r->back = det < 0;
    if (r->cull == 2 ? !r->back : r->cull == 3 ? r->back : 0) return;
    if (r->sm && r->fill == 3) { rx_tri_sm(r, a, b, c); return; }
    if (r->fill != 3) { if (r->fill == 2) { rx_line(r, a, b); rx_line(r, b, c); rx_line(r, c, a); } else { rx_point(r, a, 1); rx_point(r, b, 1); rx_point(r, c, 1); } return; }
    /* by height: t above m above u */
    if (m->Y < t->Y) { h = t; t = m; m = h; }
    if (u->Y < t->Y) { h = t; t = u; u = h; }
    if (u->Y < m->Y) { h = m; m = u; u = h; }
    ys = (t->Y + 255) >> 8; ym = (m->Y + 255) >> 8; ye = (u->Y + 255) >> 8;
    if (ys < r->clip.top) ys = r->clip.top;
    if (ye > r->clip.bottom) ye = r->clip.bottom;
    if (ys >= ye) return;
    /* the long edge t-u, and t-m then m-u on the other side */
    edge(t, u, ys, &X, &dX);
    right = cros(m->X - t->X, u->Y - t->Y, u->X - t->X, m->Y - t->Y) > 0;         /* the bend is on the right */
    for (y = ys; y < ye; ) {
        int top = y < ym, yb = top ? RX_MIN(ym, ye) : ye;
        if (top) edge(t, m, y, right ? &XR : &XL, right ? &dR : &dL); else edge(m, u, y, right ? &XR : &XL, right ? &dR : &dL);
        if (right) { XL = X; dL = dX; } else { XR = X; dR = dX; }
        for (; y < yb; y++, XL += dL, XR += dR) {
            int xa = (XL + 65535) >> 16, xb = (XR + 65535) >> 16;
            if (xa < r->clip.left) xa = r->clip.left;
            if (xb > r->clip.right) xb = r->clip.right;
            if (xa >= xb) continue;
            if (!how) how = setup(r, a, b, c);   /* (many small ones have no pixel at all) */
            if (how == 2) rx_fix_run(r, y, xa, xb - xa); else span(r, y, xa, xb - xa);
        }
        if (right) X = XL; else X = XR;
    }
}
/* Two triangles that make an upright rectangle - each sprite, each tile, each
 * full-screen layer - as one: abc, and its neighbour behind the edge bc, whose
 * third corner is d.  Everything must run evenly from corner to corner. */
int rx_rect(RXRS *r, const RXV *a, const RXV *b, const RXV *c, const RXV *d)
{
    const RXV *q[4], *at[4], *o, *h, *v; int i, k, y, ye, xa, xb, one; float xl, xr, yt, yb, w;
    if (r->sm || r->fill != 3 || r->anyproj || r->zslope != 0 || r->solid || a->q != b->q || a->q != c->q || a->q != d->q || a->x == d->x || a->y == d->y) return 0;
    q[0] = a; q[1] = b; q[2] = c; q[3] = d; at[0] = at[1] = at[2] = at[3] = NULL;
    xl = RX_MIN(a->x, d->x); xr = RX_MAX(a->x, d->x); yt = RX_MIN(a->y, d->y); yb = RX_MAX(a->y, d->y);
    for (i = 0; i < 4; i++) {
        if ((q[i]->x != xl && q[i]->x != xr) || (q[i]->y != yt && q[i]->y != yb)) return 0;
        at[(q[i]->x == xr) + 2 * (q[i]->y == yb)] = q[i];
    }
    if (!at[0] || !at[1] || !at[2] || !at[3]) return 0;
    o = at[0]; h = at[1]; v = at[2];             /* the left top corner, the one beside it, the one below it */
    one = a->dc == b->dc && b->dc == c->dc && c->dc == d->dc;
    if ((r->flat && !one) || (r->as >= 0 && !(a->sc == b->sc && b->sc == c->sc && c->sc == d->sc))) return 0;
    r->back = cros(b->X - a->X, c->Y - a->Y, c->X - a->X, b->Y - a->Y) < 0;
    if (r->cull == 2 ? !r->back : r->cull == 3 ? r->back : 0) return 1;
    r->persp = 0; r->w = w = o->q != 0 ? 1.0f / o->q : 1.0f; r->x0 = xl; r->y0 = yt;
    r->dk = r->ad < 0 || one; r->sk = r->as >= 0; r->nact = 0;
    for (k = 0; k < r->na; k++) {
        int j = r->al[k]; float f = ((const float *)o)[j], e = ((const float *)a)[j] + ((const float *)d)[j] - ((const float *)b)[j] - ((const float *)c)[j], m = 1;
        if (k > 1) {
            if ((k >= r->ad && k < r->ad + 4 && r->dk) || (r->as >= 0 && k >= r->as && k < r->as + 3)) continue;
            r->act[r->nact++] = k; m = o->q;
        }
        if (e > 1e-5f || e < -1e-5f) return 0;
        r->g[k].v = f * m; r->g[k].dx = (((const float *)h)[j] - f) * m / (xr - xl); r->g[k].dy = (((const float *)v)[j] - f) * m / (yb - yt);
    }
    constants(r, o->dc, o->sc);
    if (o->X == h->X || o->Y == v->Y) return 1;  /* thinner than anything */
    { RXGEO g; shape(&g, o, h->X - o->X, 0, 0, v->Y - o->Y, cros(h->X - o->X, v->Y - o->Y, 0, 0)); zplane(r, &g, o->Z, h->Z, v->Z, 0); }
    xa = (o->X + 255) >> 8; xb = (h->X + 255) >> 8; y = (o->Y + 255) >> 8; ye = (v->Y + 255) >> 8;
    if (xa < r->clip.left) xa = r->clip.left;
    if (xb > r->clip.right) xb = r->clip.right;
    if (y < r->clip.top) y = r->clip.top;
    if (ye > r->clip.bottom) ye = r->clip.bottom;
    if (xa >= xb) return 1;
    if (!r->dk && r->g[r->ad].dx == 0 && r->g[r->ad + 1].dx == 0 && r->g[r->ad + 2].dx == 0 && r->g[r->ad + 3].dx == 0) {
        /* a colour that only changes from row to row (a sky): one colour for each row */
        int *P = r->I + r->ad, *D = r->J + r->ad; DWORD t;
        for (i = k = 0; i < r->nact; i++) if (r->act[i] < r->ad || r->act[i] > r->ad + 3) r->act[k++] = r->act[i];
        r->nact = k; r->dk = 1; D[0] = D[1] = D[2] = D[3] = 0;
        for (; y < ye; y++) {
            for (i = 0; i < 4; i++) P[i] = rx_f2i((r->g[r->ad + i].v + ((float)y - yt) * r->g[r->ad + i].dy) * w * 65536.0f);
            ramp(P, D, &t, 1); constants(r, t, r->ksv);
            span(r, y, xa, xb - xa);
        }
        return 1;
    }
    for (; y < ye; y++) span(r, y, xa, xb - xa);
    return 1;
}
/* one pixel with the values of v */
static void dot(RXRS *r, const RXV *v, int x, int y)
{
    int k;
    if (x < r->clip.left || x >= r->clip.right || y < r->clip.top || y >= r->clip.bottom) return;
    if (r->sm) { rx_dot_sm(r, v, x, y); return; }
    r->dk = r->ad < 0; r->sk = 0;
    if (r->dk) constants(r, v->dc, v->sc);
    for (k = 2, r->nact = 0; k < r->na; k++) { r->P[k] = ((const float *)v)[r->al[k]]; r->D[k] = 0; r->act[r->nact++] = k; }
    memset(r->ux, 0, sizeof r->ux); memset(r->uy, 0, sizeof r->uy);
    r->fw = v->q != 0 ? 1.0f / v->q : 1.0f; r->fdw = 0; r->back = 0;
    zflat(r, v->z);
    whole(r, 1); rx_pix(r, y, x, 1);
}
void rx_line(RXRS *r, const RXV *a, const RXV *b)
{
    float dx = b->x - a->x, dy = b->y - a->y, l = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy); int n = ceili(l), i, k; RXV v;
    if (n > 8192) return;
    if (n < 1) n = 1;
    v = *a;
    for (i = 0; i < n; i++) {                    /* (the last point is the next line's first) */
        float f = (float)i / n, q = a->q + (b->q - a->q) * f;
        v.x = a->x + dx * f; v.y = a->y + dy * f; v.z = a->z + (b->z - a->z) * f; v.q = q;
        for (k = 2; k < r->na; k++) { int j = r->al[k]; float p = ((const float *)a)[j] * a->q, w = ((const float *)b)[j] * b->q; if (!r->flat || k >= r->ad + 8 || r->ad < 0) ((float *)&v)[j] = q != 0 ? (p + (w - p) * f) / q : 0; }
        dot(r, &v, rx_f2i(v.x), rx_f2i(v.y));
    }
}
void rx_point(RXRS *r, const RXV *a, float size)
{
    RXV v[4]; int i, c = r->cull, f = r->fill;
    if (size <= 1.0f && !r->ptsprite) { dot(r, a, rx_f2i(a->x), rx_f2i(a->y)); return; }
    for (i = 0; i < 4; i++) {
        int k;
        v[i] = *a; v[i].x += (i & 1 ? size : -size) * 0.5f; v[i].y += (i & 2 ? size : -size) * 0.5f;
        if (r->ptsprite) for (k = 0; k < 8; k++) { v[i].t[k][0] = (float)(i & 1); v[i].t[k][1] = (float)(i >> 1); }
        rx_fix_xy(&v[i]); if (r->solid) rx_fix_attr(r, &v[i]);
    }
    if (v[0].clip == 0xFFFFFFFFUL || v[3].clip == 0xFFFFFFFFUL) return;
    r->cull = 1; r->fill = 3;
    rx_tri(r, &v[0], &v[1], &v[2]); rx_tri(r, &v[1], &v[3], &v[2]);
    r->cull = c; r->fill = f;
}

/* what dxsm.c needs of all this */
void (*rx_tri_sm)(RXRS *r, const RXV *a, const RXV *b, const RXV *c); void (*rx_dot_sm)(RXRS *r, const RXV *v, int x, int y);
void rx_edge(const RXV *a, const RXV *b, int y, int *X, int *dX) { edge(a, b, y, X, dX); }
void rx_zsetup(RXRS *r, const RXV *a, const RXV *b, const RXV *c)
{
    RXGEO g; const int bx = b->X - a->X, by = b->Y - a->Y, cx = c->X - a->X, cy = c->Y - a->Y;
    shape(&g, a, bx, by, cx, cy, cros(bx, cy, cx, by)); zplane(r, &g, a->Z, b->Z, c->Z, r->zslope);
}
void rx_zone(RXRS *r, float z) { zflat(r, z); }
int  rx_cmpf(int f, DWORD a, DWORD b) { return cmpf(f, a, b); }
BYTE rx_sop(int op, BYTE v, int ref) { return sop(op, v, ref); }
void rx_out32(const RXRS *r, DWORD *d, const DWORD *c, const BYTE *m, int n) { out32(r, d, c, m, n); }

/* ---- before drawing ----------------------------------------------------------- */
/* does this operation read the stage's texture?  (A texture that is set but
 * not asked for - a Multimedia Fusion game's sky is a plain colour gradient
 * with the last sprite's texture still in place - must not be sampled.) */
int rx_takestex(int op, const DWORD *a)
{
    if (op <= 1) return 0;
    if (op == 13 || op == 15) return 1;                      /* BLENDTEXTUREALPHA(PM) */
    return (op != 3 && (a[1] & 15) == 2) || (op != 2 && (a[2] & 15) == 2) || (op >= 25 && (a[0] & 15) == 2);
}
void rx_ras_begin(RXRS *r)
{
    int i, k, n = 0, sb = r->sb, db = r->db; const BYTE *look = NULL, *set = NULL, *proj = NULL, *raw = NULL;
    if (!g_rcp[1]) for (i = 1; i <= RXN; i++) g_rcp[i] = 1.0f / i;
    if (r->black[0] != 0xFF000000UL) fillk(r->black, 0xFF000000UL, RXN);
    if (r->tf != r->ktfv || !r->nb) { r->ktfv = r->tf; fillk(r->ktf, r->tf, RXN); }
    for (i = 0; i < r->nst; i++) if (!r->nb || r->s[i].k != r->kstv[i]) { r->kstv[i] = r->s[i].k; fillk(r->kst[i], r->s[i].k, RXN); }
    if (!r->nb) { r->kdn = r->ksn = 0; for (i = 1; i < 8; i++) { r->kstv[i] = r->s[i].k; fillk(r->kst[i], r->s[i].k, RXN); } }
    r->nb = 1;
    r->rt32 = r->rt && (r->rt->fmt == RXF_A8R8G8B8 || r->rt->fmt == RXF_X8R8G8B8); r->rtnoa = r->rt && r->rt->noa;
    if (r->rtnoa && (r->cwm & 0xFFFFFFUL) == 0xFFFFFFUL) r->cwm = 0xFFFFFFFFUL;
    /* the usual blendings have their own loops */
    if (r->blend) {
        if (sb == 12) { sb = r->sb = 5; db = r->db = 6; } else if (sb == 13) { sb = r->sb = 6; db = r->db = 5; }
        if (r->rtnoa) r->bopa = 0;
        /* The alpha of the target is not written: how it would be blended does
         * not count, and "source over" is the loop that keeps the old one.
         * (Minecraft's title draws its background 64 times that way; pixel by
         * pixel through bop() that was most of a minute for one picture on
         * NT 3.1 in QEMU.) */
        if (r->cwm == 0xFFFFFFUL && r->bop == 1 && sb == 5 && db == 6) { r->sba = 1; r->dba = 2; r->bopa = 1; r->cwm = 0xFFFFFFFFUL; }
        if (r->bopa == 1 && r->bop == 1 && r->cwm == 0xFFFFFFFFUL && sb == 5 && db == 6 && ((r->sba == 2 && (r->dba == 1 || r->dba == 6)) || (r->sba == 1 && r->dba == 2))) r->blend = 10;
        else if (r->bopa || r->bop != 1 || r->cwm != 0xFFFFFFFFUL) r->blend = 9;
        else if (sb == 5 && db == 6) r->blend = 1; else if (sb == 2 && db == 2) r->blend = 2; else if (sb == 5 && db == 2) r->blend = 3;
        else if (sb == 2 && db == 6) r->blend = 4; else if ((sb == 1 && db == 3) || (sb == 9 && db == 1)) r->blend = 5; else if (sb == 1 && db == 4) r->blend = 6;
        else if (sb == 2 && db == 1) r->blend = 0; else if (sb == 1 && db == 2) r->blend = 8; else r->blend = 9;
    } else if (!r->cwm) r->blend = 8;
    r->needa = r->blend || r->atest || (r->rt && !r->rtnoa) || r->ps;
    for (i = 0; i < r->nst; i++) if (!r->s[i].same || (r->s[i].cop >= 12 && r->s[i].cop <= 23) || ((r->s[i].ca[0] | r->s[i].ca[1] | r->s[i].ca[2]) & 0x20)) r->needa = 1;
    /* what is interpolated */
    r->al[n++] = RXV_F(z); r->al[n++] = RXV_F(q);
    r->ad = n; for (k = 0; k < 4; k++) r->al[n++] = RXV_F(d) + k;
    r->as = r->af = -1;
    r->needs = r->ps ? (rx_ps_needs(r->ps, &look, &set, &proj, &raw) & 2) != 0 : r->spec;
    if (r->ps) r->spec = 0;
    if (!r->ps) for (i = 0; i < r->nst; i++) for (k = 0; k < 3; k++) if ((r->s[i].ca[k] & 15) == 4 || (r->s[i].aa[k] & 15) == 4) r->needs = 1;
    if (r->needs) { r->as = n; for (k = 0; k < 3; k++) r->al[n++] = RXV_F(s) + k; }
    if (r->fog == 1) { r->af = n; r->al[n++] = RXV_F(s) + 3; }
    r->rawat = n; r->asa = 0;
    if (r->ps) {
        r->asa = n; r->al[n++] = RXV_F(sa);
        for (i = 0; i < 8; i++) if (raw[i]) { r->raw[i] = n; for (k = 0; k < raw[i]; k++) r->al[n++] = RXV_F(t) + i * 4 + k; }
    }
    r->nused = 0; r->anyproj = 0; r->lod = 0; r->ta = n;
    if (r->ps) {                                 /* the shader says which stage reads its texture along the line, and with whose coordinates */
        for (i = 0; i < r->nst; i++) {
            r->s[i].use = 0; if (!look[i] || !r->s[i].tex) continue;
            if (r->s[i].min != r->s[i].mag || (r->s[i].mip && r->s[i].tex->nlev > 1)) r->lod = 1;
            if (!(look[i] & 5) || n + 3 > RX_FOGAT) continue;
            r->s[i].use = 1; r->s[i].set = i; r->used[r->nused++] = i; r->at[i] = n; if (proj[i]) r->proj[i] = 1; if (r->proj[i]) r->anyproj = 1;
            r->al[n++] = RXV_F(t) + set[i] * 4; r->al[n++] = RXV_F(t) + set[i] * 4 + 1; if (r->proj[i] || r->s[i].tex->nface == 6) r->al[n++] = RXV_F(t) + set[i] * 4 + (proj[i] == 4 ? 3 : 2);
        }
    } else {
    for (i = 0; i < r->nst; i++) r->s[i].use = r->s[i].tex && (rx_takestex(r->s[i].cop, r->s[i].ca) || (!r->s[i].same && rx_takestex(r->s[i].aop, r->s[i].aa)));
    for (i = 0; i < r->nst; i++) if (r->s[i].use && (r->s[i].min != r->s[i].mag || (r->s[i].mip && r->s[i].tex->nlev > 1))) r->lod = 1;
    for (i = 0; i < r->nst; i++) if (r->s[i].use) {
        int s = r->s[i].set;
        for (k = 0; k < r->nused; k++) if (r->used[k] == s) break;
        if (k < r->nused) continue;
        r->used[r->nused++] = s; r->at[s] = n; if (r->proj[s]) r->anyproj = 1;
        { int c = r->proj[s] ? 3 : 2; for (k = i; k < r->nst; k++) if (r->s[k].use && r->s[k].set == s && r->s[k].tex->nface == 6) c = 3; for (k = 0; k < c; k++) r->al[n++] = RXV_F(t) + s * 4 + k; }
    }
    }
    r->na = n;
    for (i = 0; i < r->ta; i++) r->mul[i] = 65536.0f;
    if (r->af >= 0) r->mul[r->af] = 65536.0f * 256.0f / 255.0f;
    r->whole = !r->anyproj;
    for (i = 0; i < r->nst; i++) if (r->s[i].use) {
        const RXTEX *x = r->s[i].tex; k = r->at[r->s[i].set];
        if (x->nface == 6) { r->whole = 0; r->mul[k] = r->mul[k + 1] = r->mul[k + 2] = 65536.0f; } else { r->mul[k] = x->lev[0][0].w * 65536.0f; r->mul[k + 1] = x->lev[0][0].h * 65536.0f; r->mul[k + 2] = 65536.0f; }
    }
    r->trim = r->zb && r->ztest && r->zfunc == 4 && !r->stencil;
    for (i = r->ckey = 0; i < r->nst; i++) if (r->s[i].ckey && r->s[i].use) r->ckey = 1;
    /* the plain cases of fastrow() */
    r->fast = 0;
    if (r->rt32 && !r->ps && !r->ckey && r->nst <= 1 && !r->fog && !r->spec && r->as < 0 && r->blend <= 6 && r->cwm == 0xFFFFFFFFUL && !(r->zb && (r->ztest || r->stencil || r->zwrite)) &&
        (!r->atest || r->atest == 8 || (r->blend && ((r->atest == 7 && r->aref == 1) || (r->atest == 5 && r->aref == 0))))) {
        const RXSTG *t = &r->s[0]; int a1 = (int)t->ca[1], a2 = (int)t->ca[2], op = r->nst ? t->cop : 3;       /* arguments: 0 diffuse, 1 current (the same in the first stage), 2 texture */
        if (!r->nst) r->fast = 1;
        else if (t->same && !t->temp) {
            if (op == 2 || op == 3) { int a = op == 2 ? a1 : a2; r->fast = a < 2 ? 1 : a == 2 && t->use ? 2 : 0; }
            else if (op == 4 && ((a1 < 2 && a2 == 2) || (a1 == 2 && a2 < 2)) && t->use) r->fast = 3;
        }
        if (r->fast > 1 && (t->tex->nface != 1 || r->lod || t->top || r->anyproj || t->min != t->mag)) r->fast = 0;
    }
    /* the usual surface of dxfix.c */
    r->solid = 0; if (rx_counting) { r->fast = 0; return; }
    if (r->rt32 && !r->ps && r->nst == 1 && r->zb && r->ztest && r->zfunc == 4 && !r->stencil && !r->ckey && !r->spec && r->as < 0 && !r->anyproj && (r->blend < 2 || r->blend == 3) && r->cwm == 0xFFFFFFFFUL && r->atest != 1) {
        const RXSTG *t = &r->s[0]; int a1 = (int)t->ca[1], a2 = (int)t->ca[2];
        r->solid = t->use && t->tex->nface == 1 && t->same && !t->temp && t->cop == 4 && ((a1 < 2 && a2 == 2) || (a1 == 2 && a2 < 2)) && t->min == 2 && t->mag == 2 && rx_fix_begin(r);
    }
}
void rx_clear(RXLEV *rt, RXLEV *zb, const RECT *rc, DWORD flags, DWORD color, float z, DWORD st)
{
    if ((flags & 1) && rt && rx_iswide(rt->fmt)) {
        const int sz = rx_fmt(rt->fmt)->bits / 8; int x, y, x0 = RX_MAX(rc->left, 0), x1 = RX_MIN(rc->right, rt->w), y0 = RX_MAX(rc->top, 0), y1 = RX_MIN(rc->bottom, rt->h); BYTE v[16];
        rx_from32(rt->fmt, &color, v, 1); rt->dirty = 1;
        for (y = y0; y < y1; y++) { BYTE *q = rt->bits + y * rt->pitch + x0 * sz; for (x = x0; x < x1; x++, q += sz) memcpy(q, v, sz); }
    } else if ((flags & 1) && rt) { RXIMG d; d.bits = rt->bits; d.pitch = rt->pitch; d.w = rt->w; d.h = rt->h; d.fmt = rt->fmt; d.pal = NULL; rx_fill(&d, rc, rx_color(rt->fmt, color)); rt->dirty = 1; }
    if ((flags & 6) && zb) {
        DWORD v = 0, k = ((flags & 2) ? 0xFFFFFF00UL : 0) | ((flags & 4) ? 0xFF : 0); int x, y, x0 = RX_MAX(rc->left, 0), x1 = RX_MIN(rc->right, zb->w), y0 = RX_MAX(rc->top, 0), y1 = RX_MIN(rc->bottom, zb->h);
        if (z < 0) z = 0; else if (z > 1) z = 1;
        v = (((DWORD)rx_f2i(z * 2147483391.0) << 1) & 0xFFFFFF00UL) | (st & 0xFF);
        for (y = y0; y < y1; y++) { DWORD *q = (DWORD *)(zb->bits + y * zb->pitch); if (k == 0xFFFFFFFFUL) for (x = x0; x < x1; x++) q[x] = v; else for (x = x0; x < x1; x++) q[x] = (v & k) | (q[x] & ~k); }
    }
}
