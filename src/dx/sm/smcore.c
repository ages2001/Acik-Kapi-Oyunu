/*
 * smcore.c - RetroExtender DirectX: shaders of version 2 and 3, the counting
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Compiled by GCC, twice: SM(x) = sse_x with SSE2, x87_x without any of it.
 * One instruction is one short loop over all pixels, which the compiler turns
 * into steps of four.  No library function is called from here.
 */
#include "smcore.h"
#include "../dxshops.h"
#include <stddef.h>
typedef unsigned int U32; typedef unsigned short U16; typedef unsigned char U8;
#define ALN __attribute__((aligned(16)))
#define R_ __restrict__
#define FOR for (i = 0; i < n; i++)
#define HUGE_ 3.402823466e+38f
#define EXPORT __attribute__((force_align_arg_pointer, used))

/* ---- functions, a row at a time ------------------------------------------------------- */
#define BITS(p) ((int *)(p))
static inline float flr(float v) { float t = (float)(int)v; t -= t > v ? 1.0f : 0.0f; return v < 8388608.0f && v > -8388608.0f ? t : v; }
static void r_fill(float *R_ o, float v, int n) { int i; FOR o[i] = v; }
static void r_copy(float *R_ o, const float *R_ a, int n) { int i; FOR o[i] = a[i]; }
static void r_exp2(float *R_ o, const float *R_ a, int n)
{
    int i;
    FOR {
        float v = a[i] < -126.0f ? -126.0f : a[i], k, f, p; int e;
        v = v > 127.99999f ? 127.99999f : v; k = (float)(int)v; k -= k > v ? 1.0f : 0.0f; f = v - k; e = ((int)k + 127) << 23;
        p = 1.0f + f * (0.69314718f + f * (0.24022651f + f * (0.055504109f + f * (0.0096181291f + f * (0.0013333558f + f * (0.00015403530f + f * 0.000015252734f))))));
        union { int i; float f; } u; u.i = e; o[i] = a[i] < -126.0f ? 0.0f : p * u.f;
    }
}
static void r_log2(float *R_ o, const float *R_ a, int n)                       /* of the amount; 0: the smallest number */
{
    int i;
    FOR {
        union { float f; int i; } u, m; float t, t2, e, l; int big;
        u.f = a[i]; u.i &= 0x7FFFFFFF; m.i = (u.i & 0x7FFFFF) | 0x3F800000; big = m.f > 1.41421356f ? 1 : 0;
        e = (float)((u.i >> 23) - 127 + big); t = m.f * (big ? 0.5f : 1.0f); t = (t - 1.0f) / (t + 1.0f); t2 = t * t;
        l = e + t * (2.8853900f + t2 * (0.96179669f + t2 * (0.57707802f + t2 * (0.41219858f + t2 * 0.32059890f))));
        o[i] = u.i == 0 ? -HUGE_ : l;
    }
}
static void r_sin(float *R_ o, const float *R_ a, float add, int n)             /* sin(a + add) */
{
    int i;
    FOR {
        float x = a[i], k = x * 0.15915494f + add * 0.15915494f + 0.5f, f = (float)(int)k, y;
        f -= f > k ? 1.0f : 0.0f; x = x - f * 6.28125f; x = x - f * 0.00193530717f + add;
        x = x > 1.57079633f ? 3.14159265f - x : x; x = x < -1.57079633f ? -3.14159265f - x : x; y = x * x;
        o[i] = x * (1.0f + y * (-0.16666667f + y * (0.0083333310f + y * (-0.00019840874f + y * (2.7525562e-6f + y * -2.3889859e-8f)))));
    }
}

/* ---- sources and results ---------------------------------------------------------------- */
static int g_al;
static const float *src(const SMCTX *x, const SMSRC *s, int c, float *R_ t, int n)
{
    const float *R_ p; int i; const int k = s->sw[c];
    if (!s->rel) p = x->r[s->reg][k];
    else if (s->reg < SMR_C) p = x->r[s->reg + (g_al < 0 ? 0 : g_al > 15 ? 15 : g_al)][k];            /* an input by aL */
    else if (s->rel == 2) { int q = s->num + g_al; r_fill(t, q >= 0 && q < x->nc ? x->c[q][k] : 0, n); p = t; }
    else { const float *a = x->r[SMR_ADDR][s->relsw]; FOR { int q = s->num + (int)a[i]; t[i] = q >= 0 && q < x->nc ? x->c[q][k] : 0; } p = t; }
    if (s->abs) { if (s->neg) FOR BITS(t)[i] = ((const int *)p)[i] | (int)0x80000000; else FOR BITS(t)[i] = ((const int *)p)[i] & 0x7FFFFFFF; return t; }
    if (s->neg) { FOR BITS(t)[i] = ((const int *)p)[i] ^ (int)0x80000000; return t; }
    return p;
}
static SMROW S0[4] ALN, S1[4] ALN, S2[4] ALN, S3[4] ALN, T[4] ALN; static int E[SMN] ALN, M[SMN] ALN;
/* a result's end: 0..1, only where the mask says */
static void put(float *R_ d, const float *R_ t, int sat, const int *R_ m, int n)
{
    int i;
    if (!m) { if (sat) FOR { float v = t[i]; v = v > 0 ? v : 0; d[i] = v < 1 ? v : 1; } else r_copy(d, t, n); return; }
    if (sat) FOR { float v = t[i]; v = v > 0 ? v : 0; v = v < 1 ? v : 1; d[i] = m[i] ? v : d[i]; }
    else FOR BITS(d)[i] = (((const int *)t)[i] & m[i]) | (BITS(d)[i] & ~m[i]);
}
static int any(const int *m, int n) { int i, o = 0; FOR o |= m[i]; return o; }
static int all(const int *m, int n) { int i, o = -1; FOR o &= m[i]; return o; }

/* ---- textures ------------------------------------------------------------------------------- */
static float g_lin[256];                         /* sRGB, decoded */
static float half(U16 h)
{
    union { U32 i; float f; } u; const U32 e = h >> 10 & 31, m = h & 1023;
    if (e == 0) { u.f = (float)m * (1.0f / 16777216.0f); u.i |= (U32)(h & 0x8000) << 16; return u.f; }
    u.i = (U32)(h & 0x8000) << 16 | (e == 31 ? 0x7F800000u : (e + 112) << 23) | m << 13; return u.f;
}
static U16 tohalf(float f)
{
    union { float f; U32 i; } u; U32 s, a; u.f = f; s = u.i >> 16 & 0x8000; a = u.i & 0x7FFFFFFF;
    if (a >= 0x47800000u) return (U16)(s | (a > 0x7F800000u ? 0x7E00 : a >= 0x7F800000u ? 0x7C00 : 0x7BFF));
    if (a < 0x38800000u) { u.i = a; return (U16)(s | (U32)(int)(u.f * 16777216.0f + 0.5f)); }
    a = a - 0x38000000u + 0x1000; return (U16)(s | (a >> 13 > 0x7BFF ? 0x7BFF : a >> 13));
}
static void texel(int fmt, const U8 *p, float *o)          /* r g b a */
{
    const float *f = (const float *)p; const U16 *w = (const U16 *)p; o[0] = o[1] = o[2] = o[3] = 1.0f;
    switch (fmt) {
    case SMF_ARGB: o[0] = p[2] * (1.0f / 255); o[1] = p[1] * (1.0f / 255); o[2] = p[0] * (1.0f / 255); o[3] = p[3] * (1.0f / 255); break;
    case SMF_R16F: o[0] = half(w[0]); break; case SMF_GR16F: o[0] = half(w[0]); o[1] = half(w[1]); break;
    case SMF_ARGB16F: o[0] = half(w[0]); o[1] = half(w[1]); o[2] = half(w[2]); o[3] = half(w[3]); break;
    case SMF_R32F: o[0] = f[0]; break; case SMF_GR32F: o[0] = f[0]; o[1] = f[1]; break; case SMF_ARGB32F: o[0] = f[0]; o[1] = f[1]; o[2] = f[2]; o[3] = f[3]; break;
    case SMF_GR16: o[0] = w[0] * (1.0f / 65535); o[1] = w[1] * (1.0f / 65535); break;
    case SMF_ARGB16: o[0] = w[0] * (1.0f / 65535); o[1] = w[1] * (1.0f / 65535); o[2] = w[2] * (1.0f / 65535); o[3] = w[3] * (1.0f / 65535); break;
    case SMF_L16: o[0] = o[1] = o[2] = w[0] * (1.0f / 65535); break;
    case SMF_DEPTH: o[0] = o[1] = o[2] = o[3] = (float)(*(const U32 *)p >> 8) * (1.0f / 16777215.0f); break;
    case SMF_V8U8: o[0] = (signed char)p[0] * (1.0f / 127); o[1] = (signed char)p[1] * (1.0f / 127); if (o[0] < -1) o[0] = -1; if (o[1] < -1) o[1] = -1; break;
    case SMF_Q8W8V8U8: { int k; for (k = 0; k < 4; k++) { o[k] = (signed char)p[k] * (1.0f / 127); if (o[k] < -1) o[k] = -1; } break; }
    case SMF_V16U16: o[0] = (short)w[0] * (1.0f / 32767); o[1] = (short)w[1] * (1.0f / 32767); if (o[0] < -1) o[0] = -1; if (o[1] < -1) o[1] = -1; break;
    default: break;
    }
}
static const U8 g_size[SMF_FORMATS] = { 4, 2, 4, 8, 4, 8, 16, 4, 8, 2, 4, 2, 4, 4 };
/* a whole texel number within the texture; -1: the border's colour */
static inline int wrap(int v, int n, int mode)
{
    switch (mode) {
    case 1: if (!(n & (n - 1))) return v & (n - 1); v %= n; return v < 0 ? v + n : v;
    case 2: { const int m = 2 * n; v %= m; if (v < 0) v += m; return v < n ? v : m - 1 - v; }
    case 4: return v < 0 || v >= n ? -1 : v;
    case 5: if (v < 0) v = -1 - v; return v < n ? v : n - 1;
    default: return v < 0 ? 0 : v < n ? v : n - 1;
    }
}
static const SMLEV *LV[SMN]; static const U8 *BP[SMN]; static float LN[SMN] ALN; static int g_edge;           /* for every pixel: the level, its slice's first texel, 1 filtered or 0 */
/* one slice of one level; ref: compare with the depth there */
static void plane2(const SMTEX *t, const float *R_ u, const float *R_ v, const float *ref, SMROW *o, int n)
{
    static float X[SMN] ALN, Y[SMN] ALN, W[SMN] ALN, H[SMN] ALN, A[SMN] ALN, B[SMN] ALN; static int IX[SMN] ALN, IY[SMN] ALN; static U32 t0[SMN] ALN, t1[SMN] ALN, t2[SMN] ALN, t3[SMN] ALN; int i, c, line = 0;
    if (LV[0] == LV[n - 1] && LV[0] == LV[n >> 1]) { int same = 1; FOR same &= LV[i] == LV[0]; if (same) { r_fill(W, (float)LV[0]->w, n); r_fill(H, (float)LV[0]->h, n); } else goto each; }
    else { each: FOR { W[i] = (float)LV[i]->w; H[i] = (float)LV[i]->h; } }
    FOR {                                        /* (what lies far outside is no place at all; it must not leave a whole number's range) */
        float a = u[i] * W[i] - 0.5f * LN[i], b = v[i] * H[i] - 0.5f * LN[i], f, g;
        a = a > -1e8f ? a : -1e8f; a = a < 1e8f ? a : 1e8f; b = b > -1e8f ? b : -1e8f; b = b < 1e8f ? b : 1e8f;
        f = (float)(int)a; f -= f > a ? 1.0f : 0.0f; g = (float)(int)b; g -= g > b ? 1.0f : 0.0f;
        IX[i] = (int)f; IY[i] = (int)g; A[i] = (a - f) * LN[i]; B[i] = (b - g) * LN[i];
    }
    (void)X; (void)Y; FOR line |= LN[i] != 0;
    if (t->fmt == SMF_ARGB && !t->srgb && !ref) {
        const int border = t->au == 4 || t->av == 4; U32 bc = 0; if (border) { for (c = 0; c < 4; c++) { static const int sh[4] = { 16, 8, 0, 24 }; int q = (int)(t->border[c] * 255.0f + 0.5f); bc |= (U32)(q < 0 ? 0 : q > 255 ? 255 : q) << sh[c]; } }
        FOR {
            const SMLEV *l = LV[i]; const int x0 = wrap(IX[i], l->w, t->au), y0 = wrap(IY[i], l->h, t->av); const U32 *a = (const U32 *)(BP[i] + y0 * l->pitch);
            if (!line) { t0[i] = border && (x0 | y0) < 0 ? bc : a[x0]; continue; }
            { const int x1 = x0 >= 0 && x0 + 1 < l->w && t->au != 2 ? x0 + 1 : wrap(IX[i] + 1, l->w, t->au), y1 = wrap(IY[i] + 1, l->h, t->av); const U32 *b = (const U32 *)(BP[i] + y1 * l->pitch);
              if (border) { t0[i] = (x0 | y0) < 0 ? bc : a[x0]; t1[i] = (x1 | y0) < 0 ? bc : a[x1]; t2[i] = (x0 | y1) < 0 ? bc : b[x0]; t3[i] = (x1 | y1) < 0 ? bc : b[x1]; }
              else { t0[i] = a[x0]; t1[i] = a[x1]; t2[i] = b[x0]; t3[i] = b[x1]; } }
        }
        for (c = 0; c < 4; c++) {
            const int sh = c == 3 ? 24 : 16 - 8 * c; float *R_ d = o[c];
            if (c == 3 && t->noa) { r_fill(d, 1.0f, n); continue; }
            if (!line) FOR d[i] = (float)(int)(t0[i] >> sh & 255) * (1.0f / 255);
            else FOR {
                const float p = (float)(int)(t0[i] >> sh & 255), q = (float)(int)(t1[i] >> sh & 255), r = (float)(int)(t2[i] >> sh & 255), s = (float)(int)(t3[i] >> sh & 255), a = p + (q - p) * A[i], b = r + (s - r) * A[i];
                d[i] = (a + (b - a) * B[i]) * (1.0f / 255);
            }
        }
        return;
    }
    {
        const int fmt = t->fmt, sz = g_size[fmt];
        FOR {
            const SMLEV *l = LV[i]; const int xs[2] = { wrap(IX[i], l->w, t->au), wrap(IX[i] + 1, l->w, t->au) }, ys[2] = { wrap(IY[i], l->h, t->av), wrap(IY[i] + 1, l->h, t->av) }; float k[4][4]; int q; const int nq = LN[i] != 0 ? 4 : 1;
            for (q = 0; q < nq; q++) {
                const int xx = xs[q & 1], yy = ys[q >> 1];
                if ((xx | yy) < 0) { k[q][0] = t->border[0]; k[q][1] = t->border[1]; k[q][2] = t->border[2]; k[q][3] = t->border[3]; } else texel(fmt, BP[i] + yy * l->pitch + xx * sz, k[q]);
                if (t->srgb && fmt == SMF_ARGB && (xx | yy) >= 0) { const U8 *p = BP[i] + yy * l->pitch + xx * 4; k[q][0] = g_lin[p[2]]; k[q][1] = g_lin[p[1]]; k[q][2] = g_lin[p[0]]; }
                if (ref) { const float z = ref[i] < 0 ? 0 : ref[i] > 1 ? 1 : ref[i]; k[q][0] = k[q][1] = k[q][2] = k[q][3] = z <= k[q][0] ? 1.0f : 0.0f; }
            }
            for (c = 0; c < 4; c++) {
                if (nq == 1) o[c][i] = k[0][c]; else { const float a = k[0][c] + (k[1][c] - k[0][c]) * A[i], b = k[2][c] + (k[3][c] - k[2][c]) * A[i]; o[c][i] = a + (b - a) * B[i]; }
            }
            if (t->noa && !ref) o[3][i] = 1.0f;
        }
    }
}
/* u v w: the place (w: depth, or the third part of a direction); lod: the level, or how much is added (given 2), or both unknown (0);
 * g: differences along x and y given by the program */
static void sample(const SMTEX *t, const float *R_ u, const float *R_ v, const float *R_ w, const float *ref, const float *lod, int given, const float *const *g, SMROW *o, int n)
{
    static float L[SMN] ALN, Q[SMN] ALN, FR[SMN] ALN, U[SMN] ALN, V[SMN] ALN; static SMROW o2[4] ALN; static int F[SMN] ALN, K[SMN] ALN; int i, c, mix = 0; const int kind = t->kind;
    if (!kind) { for (c = 0; c < 3; c++) r_fill(o[c], 0, n); r_fill(o[3], 1.0f, n); return; }
    if (kind == 2) {                             /* which side of the cube */
        FOR {
            const float x = u[i], y = v[i], z = w[i], ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, az = z < 0 ? -z : z; float s, q, m;
            if (ax >= ay && ax >= az) { m = ax; F[i] = x < 0; s = x < 0 ? z : -z; q = -y; } else if (ay >= az) { m = ay; F[i] = 2 + (y < 0); s = x; q = y < 0 ? -z : z; } else { m = az; F[i] = 4 + (z < 0); s = z < 0 ? -x : x; q = -y; }
            m = m > 1e-20f ? 0.5f / m : 0; U[i] = s * m + 0.5f; V[i] = q * m + 0.5f; Q[i] = m;             /* (Q: from the direction's differences to the side's) */
        }
    }
    /* the level */
    if (given != 1 && (t->nlev > 1 || t->mag != t->min)) {
        const float W = (float)t->l[0][0].w, H = (float)t->l[0][0].h, D = (float)t->l[0][0].d;
        for (i = 0; i < n; i += 4) {
            float a, b, p, q, r = 0, s = 0; int j;
            if (g) { a = 0; b = 0; for (j = 0; j < 4; j++) { p = g[0][i + j]; q = g[1][i + j]; r = g[2] ? g[2][i + j] : 0; if (kind == 2) { const float m = Q[i + j] * W; p *= m; q *= m; r *= m; } else { p *= W; q *= H; r = kind == 3 ? r * D : 0; } a = p * p + q * q + r * r; p = g[3][i + j]; q = g[4][i + j]; s = g[5] ? g[5][i + j] : 0; if (kind == 2) { const float m = Q[i + j] * W; p *= m; q *= m; s *= m; } else { p *= W; q *= H; s = kind == 3 ? s * D : 0; } b = p * p + q * q + s * s; L[i + j] = a > b ? a : b; } continue; }
            p = u[i + 1] - u[i]; q = v[i + 1] - v[i]; if (kind > 1) r = w[i + 1] - w[i]; if (kind == 2) { const float m = Q[i] * W; p *= m; q *= m; r *= m; } else { p *= W; q *= H; r *= D; } a = p * p + q * q + r * r;
            p = u[i + 2] - u[i]; q = v[i + 2] - v[i]; if (kind > 1) s = w[i + 2] - w[i]; if (kind == 2) { const float m = Q[i] * W; p *= m; q *= m; s *= m; } else { p *= W; q *= H; s *= D; } b = p * p + q * q + s * s;
            L[i] = L[i + 1] = L[i + 2] = L[i + 3] = a > b ? a : b;
        }
        r_log2(FR, L, n); FOR L[i] = FR[i] * 0.5f + t->bias;
        if (given == 2) FOR L[i] += lod[i];
    } else if (given == 1) FOR L[i] = lod[i] + t->bias; else r_fill(L, -1.0f, n);
    if (kind != 2) { u = u; } else { u = U; v = V; }
    { const int top = t->nlev - 1, low = t->maxlev < top ? t->maxlev : top; const float lnmag = t->mag >= 2 ? 1.0f : 0.0f, lnmin = t->min >= 2 ? 1.0f : 0.0f;
      FOR {
          float a = L[i]; int k;
          LN[i] = a <= 0 ? lnmag : lnmin; a = a > (float)low ? a : (float)low; a = a < (float)top ? a : (float)top;
          if (t->mip == 0) { k = low; FR[i] = 0; } else if (t->mip == 1) { k = (int)(a + 0.5f); FR[i] = 0; } else { k = (int)a; FR[i] = a - (float)k; if (FR[i] > 0) mix = 1; }
          K[i] = k; LV[i] = &t->l[kind == 2 ? F[i] : 0][k];
      } }
    for (;;) {
        static SMROW oz[4] ALN; static float FZ[SMN] ALN; SMROW *d = mix == 2 ? o2 : o;
        if (kind == 3) {
            static int Z1[SMN]; int two = 0;
            FOR { const SMLEV *l = LV[i]; float z = w[i] * (float)l->d - 0.5f * LN[i], f; int a, b; z = z > -1e6f ? z < 1e6f ? z : 1e6f : -1e6f; f = flr(z); FZ[i] = (z - f) * LN[i]; a = wrap((int)f, l->d, t->aw); b = wrap((int)f + 1, l->d, t->aw); if (a < 0) a = 0; if (b < 0) b = 0; BP[i] = l->bits + a * l->slice; Z1[i] = b; if (FZ[i] > 0) two = 1; }
            plane2(t, u, v, NULL, d, n);
            if (two) { FOR BP[i] = LV[i]->bits + Z1[i] * LV[i]->slice; plane2(t, u, v, NULL, oz, n); for (c = 0; c < 4; c++) FOR d[c][i] += (oz[c][i] - d[c][i]) * FZ[i]; }
        } else { FOR BP[i] = LV[i]->bits; plane2(t, u, v, ref, d, n); }
        if (mix != 1) break;
        mix = 2; FOR { const int k = K[i] + 1 < t->nlev ? K[i] + 1 : K[i]; LV[i] = &t->l[kind == 2 ? F[i] : 0][k]; }
    }
    if (mix == 2) for (c = 0; c < 4; c++) FOR o[c][i] += (o2[c][i] - o[c][i]) * FR[i];
    (void)g_edge;
}

/* ---- running a program -------------------------------------------------------------------------- */
#define SRC(k, c) src(x, &I->s[k], c, k == 0 ? S0[c] : k == 1 ? S1[c] : k == 2 ? S2[c] : S3[c], n)
#define EACH1(X) for (c = 0; c < 4; c++) if (m >> c & 1) { const float *R_ a = SRC(0, c); float *R_ o = way ? T[c] : D[c]; FOR o[i] = (X); } break
#define EACH2(X) for (c = 0; c < 4; c++) if (m >> c & 1) { const float *R_ a = SRC(0, c), *R_ b = SRC(1, c); float *R_ o = way ? T[c] : D[c]; FOR o[i] = (X); } break
#define EACH3(X) for (c = 0; c < 4; c++) if (m >> c & 1) { const float *R_ a = SRC(0, c), *R_ b = SRC(1, c), *R_ e = SRC(2, c); float *R_ o = way ? T[c] : D[c]; FOR o[i] = (X); } break
#define ONEROW for (c = 0; c < 4; c++) if (m >> c & 1) r_copy(way ? T[c] : D[c], t, n); break
static void compare(const float *R_ a, const float *R_ b, int how, int *R_ o, int n)
{
    int i;
    switch (how) {
    case 1: FOR o[i] = -(a[i] > b[i]); break; case 2: FOR o[i] = -(a[i] == b[i]); break; case 3: FOR o[i] = -(a[i] >= b[i]); break;
    case 4: FOR o[i] = -(a[i] < b[i]); break; case 5: FOR o[i] = -(a[i] != b[i]); break; case 6: FOR o[i] = -(a[i] <= b[i]); break; default: FOR o[i] = 0; break;
    }
}
static void one(const SMI *I, SMCTX *x, int on)
{
    static float t[SMN] ALN, t2[SMN] ALN, t3[SMN] ALN; const int n = x->n, m = I->mask; int i, c; const int *mk = on ? E : NULL; SMROW *D = x->r[I->d]; const int way = on || I->sat || I->own || I->pred || I->drel;
    if (I->drel) { int q = I->d + g_al; D = x->r[q < SMR_OUT ? SMR_OUT : q > SMR_OUT + 15 ? SMR_OUT + 15 : q]; }
    switch (I->op) {
    case SH_MOV: if (!way) { for (c = 0; c < 4; c++) if (m >> c & 1) { const float *a = SRC(0, c); if (a != D[c]) r_copy(D[c], a, n); } return; } EACH1(a[i]);
    case SH_ADD: EACH2(a[i] + b[i]); case SH_SUB: EACH2(a[i] - b[i]); case SH_MUL: EACH2(a[i] * b[i]); case SH_MAD: EACH3(a[i] * b[i] + e[i]);
    case SH_MIN: EACH2(a[i] < b[i] ? a[i] : b[i]); case SH_MAX: EACH2(a[i] >= b[i] ? a[i] : b[i]); case SH_SLT: EACH2(a[i] < b[i] ? 1.0f : 0.0f); case SH_SGE: EACH2(a[i] >= b[i] ? 1.0f : 0.0f);
    case SH_LRP: EACH3(a[i] * (b[i] - e[i]) + e[i]); case SH_CMP: EACH3(a[i] >= 0 ? b[i] : e[i]); case SH_CND: EACH3(a[i] > 0.5f ? b[i] : e[i]);
    case SH_FRC: for (c = 0; c < 4; c++) if (m >> c & 1) { const float *R_ a = SRC(0, c); float *R_ o = way ? T[c] : D[c]; FOR { float v = a[i], f = (float)(int)v; f -= f > v ? 1.0f : 0.0f; o[i] = v < 8388608.0f && v > -8388608.0f ? v - f : 0.0f; } } break;
    case SH_ABS: EACH1(a[i] < 0 ? -a[i] : a[i]); case SH_SGN: EACH1(a[i] < 0 ? -1.0f : a[i] > 0 ? 1.0f : 0.0f);
    case SH_DP3: { const float *R_ a = SRC(0, 0), *R_ b = SRC(1, 0), *R_ e = SRC(0, 1), *R_ f = SRC(1, 1), *R_ g = SRC(0, 2), *R_ h = SRC(1, 2); FOR t[i] = a[i] * b[i] + e[i] * f[i] + g[i] * h[i]; ONEROW; }
    case SH_DP4: { const float *R_ a = SRC(0, 0), *R_ b = SRC(1, 0), *R_ e = SRC(0, 1), *R_ f = SRC(1, 1), *R_ g = SRC(0, 2), *R_ h = SRC(1, 2), *R_ j = SRC(0, 3), *R_ k = SRC(1, 3); FOR t[i] = a[i] * b[i] + e[i] * f[i] + g[i] * h[i] + j[i] * k[i]; ONEROW; }
    case SH_DP2ADD: { const float *R_ a = SRC(0, 0), *R_ b = SRC(1, 0), *R_ e = SRC(0, 1), *R_ f = SRC(1, 1), *R_ g = SRC(2, 3); FOR t[i] = a[i] * b[i] + e[i] * f[i] + g[i]; ONEROW; }
    case SH_RCP: { const float *R_ a = SRC(0, 3); FOR t[i] = a[i] == 0 ? HUGE_ : 1.0f / a[i]; ONEROW; }
    case SH_RSQ: { const float *R_ a = SRC(0, 3); FOR { float v = a[i] < 0 ? -a[i] : a[i]; t[i] = v == 0 ? HUGE_ : 1.0f / __builtin_sqrtf(v); } ONEROW; }
    case SH_EXP: r_exp2(t, SRC(0, 3), n); ONEROW;
    case SH_LOG: r_log2(t, SRC(0, 3), n); ONEROW;
    case SH_EXPP: r_exp2(t, SRC(0, 3), n); ONEROW; case SH_LOGP: r_log2(t, SRC(0, 3), n); ONEROW;
    case SH_POW: { const float *R_ a = SRC(0, 3), *R_ b = SRC(1, 3); r_log2(t2, a, n); FOR { float v = t2[i] * b[i]; t3[i] = v > -1000.0f ? v < 1000.0f ? v : 1000.0f : -1000.0f; } r_exp2(t, t3, n); FOR t[i] = a[i] == 0 ? b[i] == 0 ? 1.0f : 0.0f : t[i]; ONEROW; }
    case SH_LIT: {
        const float *R_ a = SRC(0, 0), *R_ b = SRC(0, 1), *R_ e = SRC(0, 3); r_log2(t2, b, n); FOR { float p = e[i] < -127.9961f ? -127.9961f : e[i] > 127.9961f ? 127.9961f : e[i], v = t2[i] * p; t3[i] = v > -1000.0f ? v : -1000.0f; } r_exp2(t, t3, n);
        FOR { t2[i] = a[i] > 0 ? a[i] : 0.0f; t[i] = a[i] > 0 && b[i] > 0 ? t[i] : 0.0f; }
        r_fill(T[0], 1.0f, n); r_copy(T[1], t2, n); r_copy(T[2], t, n); r_fill(T[3], 1.0f, n); goto whole; }
    case SH_DST: { const float *R_ a = SRC(0, 1), *R_ b = SRC(1, 1), *e = SRC(0, 2), *f = SRC(1, 3); FOR t[i] = a[i] * b[i]; r_copy(t2, e, n); r_copy(t3, f, n); r_fill(T[0], 1.0f, n); r_copy(T[1], t, n); r_copy(T[2], t2, n); r_copy(T[3], t3, n); goto whole; }
    case SH_CRS: { const float *R_ a = SRC(0, 0), *R_ b = SRC(0, 1), *R_ e = SRC(0, 2), *R_ f = SRC(1, 0), *R_ g = SRC(1, 1), *R_ h = SRC(1, 2); FOR { t[i] = b[i] * h[i] - e[i] * g[i]; t2[i] = e[i] * f[i] - a[i] * h[i]; t3[i] = a[i] * g[i] - b[i] * f[i]; } r_copy(T[0], t, n); r_copy(T[1], t2, n); r_copy(T[2], t3, n); r_fill(T[3], 0, n); goto whole; }
    case SH_NRM: {
        const float *R_ a = SRC(0, 0), *R_ b = SRC(0, 1), *R_ e = SRC(0, 2); FOR { float v = a[i] * a[i] + b[i] * b[i] + e[i] * e[i]; t[i] = v == 0 ? HUGE_ : 1.0f / __builtin_sqrtf(v); }
        for (c = 0; c < 4; c++) if (m >> c & 1) { const float *R_ q = SRC(0, c); float *R_ o = T[c]; FOR o[i] = q[i] * t[i]; }
        goto whole; }
    case SH_SINCOS: { const float *a = SRC(0, 3); r_sin(t, a, 1.57079633f, n); r_sin(t2, a, 0, n); r_copy(T[0], t, n); r_copy(T[1], t2, n); r_fill(T[2], 0, n); r_fill(T[3], 0, n); goto whole; }
    case SH_MOVA: for (c = 0; c < 4; c++) if (m >> c & 1) { const float *R_ a = SRC(0, c); float *R_ o = T[c]; FOR { float v = a[i] + 0.5f, f = (float)(int)v; f -= f > v ? 1.0f : 0.0f; o[i] = f < -8192.0f ? -8192.0f : f > 8191.0f ? 8191.0f : f; } } goto whole;
    case SH_SETP: for (c = 0; c < 4; c++) if (m >> c & 1) { const float *a = SRC(0, c), *b = SRC(1, c); compare(a, b, I->spec, M, n); put(D[c], (const float *)M, 0, mk, n); } return;
    case SH_DSX: for (c = 0; c < 4; c++) if (m >> c & 1) { const float *R_ a = SRC(0, c); float *R_ o = T[c]; for (i = 0; i < n; i += 4) { o[i] = o[i + 1] = a[i + 1] - a[i]; o[i + 2] = o[i + 3] = a[i + 3] - a[i + 2]; } } goto whole;
    case SH_DSY: for (c = 0; c < 4; c++) if (m >> c & 1) { const float *R_ a = SRC(0, c); float *R_ o = T[c]; for (i = 0; i < n; i += 4) { o[i] = o[i + 2] = a[i + 2] - a[i]; o[i + 1] = o[i + 3] = a[i + 3] - a[i + 1]; } } goto whole;
    case SH_TEXKILL: for (c = 0; c < (I->spec ? 4 : 3); c++) { const float *R_ a = x->r[I->d][c]; int *R_ k = x->kill; if (on) FOR k[i] &= ~(-(a[i] < 0) & E[i]); else FOR k[i] &= ~-(a[i] < 0); } return;
    case SH_TEX: case SH_TEXLDL: case SH_TEXLDD: {
        const SMTEX *q = &x->tex[I->samp]; const float *u = SRC(0, 0), *v = SRC(0, 1), *w = SRC(0, 2), *z = SRC(0, 3), *g[6]; static float pu[SMN] ALN, pv[SMN] ALN, pw[SMN] ALN; SMROW *o = way || I->own ? T : D; static SMROW o4[4] ALN; int full = m == 15 && !I->s[1].neg;
        if (I->op == SH_TEX && I->spec == 1) { FOR { const float k = z[i] == 0 ? HUGE_ : 1.0f / z[i]; pu[i] = u[i] * k; pv[i] = v[i] * k; pw[i] = w[i] * k; } u = pu; v = pv; w = pw; }
        for (c = 0; c < 4; c++) if (I->s[1].sw[c] != c) full = 0;
        if (I->op == SH_TEXLDD) { for (c = 0; c < 3; c++) { g[c] = SRC(2, c); g[3 + c] = SRC(3, c); } }
        sample(q, u, v, w, q->shadow ? w : NULL, z, I->op == SH_TEXLDL ? 1 : I->op == SH_TEX && I->spec == 2 ? 2 : 0, I->op == SH_TEXLDD ? g : NULL, full ? o : o4, n);
        if (!full) for (c = 0; c < 4; c++) if (m >> c & 1) r_copy(o[c], o4[I->s[1].sw[c]], n);
        if (o == T) goto whole;
        return; }
    default: return;
    }
    if (!way) return;
    goto finish;
whole:                                           /* results that were made aside */
finish:
    for (c = 0; c < 4; c++) if (m >> c & 1) {
        const int *k = mk;
        if (I->pred) { const int *R_ p = (const int *)x->r[SMR_PRED][I->prsw[c]]; const int f = I->prnot ? -1 : 0; if (on) FOR M[i] = (p[i] ^ f) & E[i]; else FOR M[i] = p[i] ^ f; k = M; }
        put(D[c], T[c], I->sat, k, n);
    }
}
EXPORT static void __cdecl run(const SMP *p, SMCTX *x)
{
    static int sv[32][SMN] ALN, cn[32][SMN] ALN, lp[4][SMN] ALN, ls[4][SMN] ALN, cm[4][SMN] ALN, gone[SMN] ALN; static struct { int uni; } fr[32]; struct { int top, left, al, step, sp; } l[4]; struct { int pc, sp, ls; } cs[4];
    const int n = x->n; int pc = 0, sp = 0, ln = 0, nc = 0, on = 0, i, guard = 65536, ret = 0;
    g_al = 0;
    if (!p->flow) { for (pc = 0; pc < p->n; pc++) one(&p->i[pc], x, 0); return; }
    FOR { E[i] = -1; gone[i] = 0; }
#define LIVE(A) { const int *R_ a_ = (A); if (ln) { const int *R_ b_ = lp[ln - 1]; FOR E[i] = a_[i] & b_[i] & ~gone[i]; } else FOR E[i] = a_[i] & ~gone[i]; on = !all(E, n); }
    while (pc < p->n && guard-- > 0) {
        const SMI *I = &p->i[pc++];
        switch (I->op) {
        case SH_IF: case SH_IFC:
            if (sp == 32) return;
            r_copy((float *)sv[sp], (const float *)E, n);
            if (I->op == SH_IF && !I->pred) { fr[sp].uni = 1 + ((x->bc[I->to >> 16] != 0) != I->prnot); if (fr[sp].uni == 1) { pc = I->to & 0xFFFF; if (p->i[pc].op == SH_ELSE) pc++; } sp++; break; }
            fr[sp].uni = 0;
            if (I->op == SH_IF) { const int *R_ q = (const int *)x->r[SMR_PRED][I->prsw[0]]; const int f = I->prnot ? -1 : 0; int *R_ o = cn[sp]; FOR o[i] = q[i] ^ f; } else { const float *a = SRC(0, 0), *b = SRC(1, 0); compare(a, b, I->spec, cn[sp], n); }
            { const int *R_ o = cn[sp]; FOR E[i] &= o[i]; } sp++; on = !all(E, n);
            if (!any(E, n)) { pc = I->to & 0xFFFF; if (p->i[pc].op == SH_ELSE) goto other; }
            break;
        case SH_ELSE: other:
            if (p->i[pc].op == SH_ELSE && I->op != SH_ELSE) { I = &p->i[pc]; pc++; }
            if (!sp) return;
            if (fr[sp - 1].uni) { pc = I->to & 0xFFFF; break; }
            { const int *R_ a = sv[sp - 1], *R_ b = cn[sp - 1]; FOR M[i] = a[i] & ~b[i]; } LIVE(M) if (!any(E, n)) pc = I->to & 0xFFFF;
            break;
        case SH_ENDIF: if (!sp) return; sp--; if (!fr[sp].uni || on || ret) LIVE(sv[sp]) break;
        case SH_LOOP: case SH_REP:
            if (ln == 4) return;
            i = x->ic[I->spec][0]; if (i <= 0 || !any(E, n)) { pc = (I->to & 0xFFFF) + 1; break; }
            l[ln].top = pc; l[ln].left = i; l[ln].al = g_al; l[ln].step = I->op == SH_LOOP ? x->ic[I->spec][2] : 0; l[ln].sp = sp; if (I->op == SH_LOOP) g_al = x->ic[I->spec][1];
            r_copy((float *)ls[ln], (const float *)E, n); r_copy((float *)lp[ln], (const float *)E, n); ln++; break;
        case SH_ENDLOOP: case SH_ENDREP: again:
            if (!ln) return;
            g_al += l[ln - 1].step; sp = l[ln - 1].sp;
            if (--l[ln - 1].left > 0 && any(lp[ln - 1], n)) { LIVE(ls[ln - 1]) if (any(E, n)) { pc = l[ln - 1].top; break; } }
            ln--; g_al = l[ln].al; LIVE(ls[ln]) break;
        case SH_BREAK: case SH_BREAKC: case SH_BREAKP:
            if (!ln) return;
            if (I->op == SH_BREAK) FOR M[i] = E[i];
            else if (I->op == SH_BREAKP) { const int *R_ q = (const int *)x->r[SMR_PRED][I->prsw[0]]; const int f = I->prnot ? -1 : 0; FOR M[i] = (q[i] ^ f) & E[i]; }
            else { const float *a = SRC(0, 0), *b = SRC(1, 0); compare(a, b, I->spec, M, n); FOR M[i] &= E[i]; }
            { int *R_ b = lp[ln - 1]; FOR { b[i] &= ~M[i]; E[i] &= ~M[i]; } } on = !all(E, n);
            if (!any(lp[ln - 1], n)) { l[ln - 1].left = 1; pc = (I->to & 0xFFFF) + 1; goto again; }
            break;
        case SH_CALLNZ: case SH_CALL:
            if (I->op == SH_CALLNZ) { if (!I->pred) { if ((x->bc[I->to >> 16] != 0) == I->prnot) break; } else { const int *R_ q = (const int *)x->r[SMR_PRED][I->prsw[0]]; const int f = I->prnot ? -1 : 0; FOR M[i] = (q[i] ^ f) & E[i]; if (!any(M, n)) break; } }
            if (nc == 4) return;
            r_copy((float *)cm[nc], (const float *)E, n); if (I->op == SH_CALLNZ && I->pred) { FOR E[i] = M[i]; on = !all(E, n); }
            cs[nc].pc = pc; cs[nc].sp = sp; cs[nc].ls = ln; nc++; pc = I->to & 0xFFFF; break;
        case SH_LABEL: if (!nc) return; goto back;
        case SH_RET:
            if (nc ? sp > cs[nc - 1].sp || ln > cs[nc - 1].ls : sp || ln) { FOR { gone[i] |= E[i]; E[i] = 0; } on = 1; ret = 1; break; }
        back:
            if (!nc) return;
            nc--; pc = cs[nc].pc; if (ret) { FOR gone[i] = 0; ret = 0; } r_copy((float *)E, (const float *)cm[nc], n); on = !all(E, n); break;
        default: one(I, x, on);
        }
    }
}

/* ---- what else is done to rows -------------------------------------------------------------------- */
EXPORT static void __cdecl fill(float *o, float v, int n) { r_fill(o, v, n); }
EXPORT static void __cdecl plane(const SMPLANE *p, const float *R_ x, const float *R_ y, const float *R_ w, float *R_ o, int n) { int i; const float v = p->v, dx = p->dx, dy = p->dy; if (w) FOR o[i] = (v + dx * x[i] + dy * y[i]) * w[i]; else FOR o[i] = v + dx * x[i] + dy * y[i]; }
EXPORT static void __cdecl persp(const SMPLANE *p, const float *R_ x, const float *R_ y, float *R_ w, int n) { int i; const float v = p->v, dx = p->dx, dy = p->dy; FOR { float q = v + dx * x[i] + dy * y[i]; w[i] = q == 0 ? 1.0f : 1.0f / q; } }
static void encode(float *R_ v, int n)           /* 0..1 -> sRGB */
{
    static float t[SMN] ALN, u[SMN] ALN; int i;
    FOR v[i] = v[i] > 0 ? v[i] < 1 ? v[i] : 1.0f : 0.0f;
    r_log2(t, v, n); FOR t[i] *= 1.0f / 2.4f; r_exp2(u, t, n); FOR v[i] = v[i] <= 0.0031308f ? v[i] * 12.92f : 1.055f * u[i] - 0.055f;
}
EXPORT static void __cdecl pack(SMROW *q, unsigned long *R_ o, int n, int srgb)
{
    const float *R_ r = q[0], *R_ g = q[1], *R_ b = q[2], *R_ a = q[3]; int i;
    if (srgb) { encode(q[0], n); encode(q[1], n); encode(q[2], n); }
#define C8(v) ((int)(((v) > 0 ? (v) < 1 ? (v) : 1.0f : 0.0f) * 255.0f + 0.5f))
    FOR o[i] = (U32)(C8(b[i]) | C8(g[i]) << 8 | C8(r[i]) << 16 | C8(a[i]) << 24);
}
EXPORT static void __cdecl fetch(int fmt, const U8 *const *at, SMROW *q, int n) { int i; FOR { float k[4]; if (at[i]) texel(fmt, at[i], k); else k[0] = k[1] = k[2] = k[3] = 0; q[0][i] = k[0]; q[1][i] = k[1]; q[2][i] = k[2]; q[3][i] = k[3]; } }
static U16 u16(float v) { return (U16)(int)((v > 0 ? v < 1 ? v : 1.0f : 0.0f) * 65535.0f + 0.5f); }
EXPORT static void __cdecl store(int fmt, U8 *const *at, SMROW *q, const int *m, int n)
{
    int i;
    FOR if (m[i]) {
        U16 *w = (U16 *)at[i]; float *f = (float *)at[i];
        switch (fmt) {
        case SMF_R16F: w[0] = tohalf(q[0][i]); break; case SMF_GR16F: w[0] = tohalf(q[0][i]); w[1] = tohalf(q[1][i]); break;
        case SMF_ARGB16F: w[0] = tohalf(q[0][i]); w[1] = tohalf(q[1][i]); w[2] = tohalf(q[2][i]); w[3] = tohalf(q[3][i]); break;
        case SMF_R32F: f[0] = q[0][i]; break; case SMF_GR32F: f[0] = q[0][i]; f[1] = q[1][i]; break; case SMF_ARGB32F: f[0] = q[0][i]; f[1] = q[1][i]; f[2] = q[2][i]; f[3] = q[3][i]; break;
        case SMF_GR16: w[0] = u16(q[0][i]); w[1] = u16(q[1][i]); break; case SMF_ARGB16: w[0] = u16(q[0][i]); w[1] = u16(q[1][i]); w[2] = u16(q[2][i]); w[3] = u16(q[3][i]); break;
        case SMF_L16: w[0] = u16(q[0][i]); break;
        default: break;
        }
    }
}
static const float *factor(int f, int c, SMROW *s, SMROW *d, const float *k, float *R_ t, int n)
{
    int i; const float *R_ a;
    switch (f) {
    case 1: r_fill(t, 0, n); break; case 3: return s[c]; case 4: a = s[c]; FOR t[i] = 1.0f - a[i]; break; case 5: return s[3]; case 6: a = s[3]; FOR t[i] = 1.0f - a[i]; break;
    case 7: return d[3]; case 8: a = d[3]; FOR t[i] = 1.0f - a[i]; break; case 9: return d[c]; case 10: a = d[c]; FOR t[i] = 1.0f - a[i]; break;
    case 11: if (c == 3) { r_fill(t, 1.0f, n); break; } { const float *R_ b = d[3]; a = s[3]; FOR { float v = 1.0f - b[i]; t[i] = a[i] < v ? a[i] : v; } } break;
    case 14: r_fill(t, k[c], n); break; case 15: r_fill(t, 1.0f - k[c], n); break; default: r_fill(t, 1.0f, n);
    }
    return t;
}
EXPORT static void __cdecl blend(SMROW *s, SMROW *d, const int *f, const float *k, int n)
{
    static float fs[SMN] ALN, fd[SMN] ALN; static SMROW o[4] ALN; int c, i;
    for (c = 0; c < 4; c++) {
        const int *g = f + (c == 3 ? 3 : 0); const float *R_ a = s[c], *R_ b = d[c], *R_ p, *R_ q; float *R_ w = o[c];
        if (g[0] == 4) { FOR w[i] = a[i] < b[i] ? a[i] : b[i]; continue; } if (g[0] == 5) { FOR w[i] = a[i] > b[i] ? a[i] : b[i]; continue; }
        p = factor(g[1], c, s, d, k, fs, n); q = factor(g[2], c, s, d, k, fd, n);
        if (g[0] == 2) FOR w[i] = a[i] * p[i] - b[i] * q[i]; else if (g[0] == 3) FOR w[i] = b[i] * q[i] - a[i] * p[i]; else FOR w[i] = a[i] * p[i] + b[i] * q[i];
    }
    for (c = 0; c < 4; c++) r_copy(s[c], o[c], n);
}
static const SMFN g_fn = { run, fill, plane, persp, pack, fetch, store, blend };
EXPORT const SMFN *__cdecl SM(sm)(void)
{
    if (((U32)S0 | (U32)E | (U32)g_lin) & 15 && sizeof(SMROW) == 1) return 0;
    if (!g_lin[255]) { int i, n = 4; for (i = 0; i < 256; i += 4) { static float a[4] ALN, b[4] ALN; int j; for (j = 0; j < 4; j++) a[j] = ((i + j) * (1.0f / 255) + 0.055f) * (1.0f / 1.055f); r_log2(b, a, n); for (j = 0; j < 4; j++) b[j] *= 2.4f; r_exp2(a, b, n); for (j = 0; j < 4; j++) g_lin[i + j] = i + j < 11 ? (i + j) * (1.0f / (255 * 12.92f)) : a[j]; } }
    return &g_fn;
}
