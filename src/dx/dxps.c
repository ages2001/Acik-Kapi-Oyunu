/*
 * dxps.c - RetroExtender DirectX: pixel shaders
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A pixel shader runs over a piece of a line, up to 64 pixels, one instruction
 * after the other: a register is four rows of numbers (red, green, blue,
 * alpha), an instruction one short loop per row.  Versions 1.0 to 1.4 have
 * whole numbers with 12 bits behind the point: these versions guarantee no more
 * than -8 to 8 with 8 to 12 bits, and the values come from bytes.
 */
#include <math.h>
#include "dxsh.h"
#include "dxfix.h"

#define ONE 4096
#define MAXN 64
enum { P_R = 0, P_T = 6, P_V = 12, P_C = 14, P_TMP = 22, P_REGS = 26 };        /* r0-5, t0-5, v0-1, c0-7, temporaries */
typedef struct { BYTE reg, mod, sw[4]; } PSRC;   /* mod: Direct3D's source modifiers */
typedef struct { WORD op; BYTE dst, mask, sat, both, clamp, set, phase; signed char shift; PSRC s[3]; } PINS;   /* both: the next one reads what this one writes, and is meant to see the old value */
struct RXPS {
    int n, ver; PINS i[32]; BYTE cdef[8]; float c[8][4]; WORD regs;       /* regs: v0 1, v1 2, v1.a 4 */
    BYTE look[8], set[8], proj[8], raw[8];                   /* look: stage n reads its texture along the line with coordinate set set[n], divided by proj (3, 4); raw: set n is used as a vector of raw components */
    WORD cuse;
};
typedef struct RXPS RXPS;
typedef int ROW[MAXN];
static ROW g_p[P_REGS][4]; static ROW g_m[3][4];             /* registers; sources with a modifier */

/* ---- texels ---------------------------------------------------------------------------- */
static int g_un[256];                            /* a byte as 0..4096 */
static void unpack(const DWORD *t, int reg, int n)
{
    int *r = g_p[reg][0], *g = g_p[reg][1], *b = g_p[reg][2], *a = g_p[reg][3], i;
    for (i = 0; i < n; i++) { DWORD v = t[i]; r[i] = g_un[v >> 16 & 255]; g[i] = g_un[v >> 8 & 255]; b[i] = g_un[v & 255]; a[i] = g_un[v >> 24]; }
}
/* stage s read at places of its own, u and v with that many bits behind the point */
static void lookup(RXRS *r, int s, const int *u, const int *v, int bits, int reg, int n)
{
    static int U[MAXN], V[MAXN]; static DWORD o[MAXN]; const RXSTG *t = &r->s[s]; int i;
    if (!t->tex || t->tex->nface == 6) { for (i = 0; i < n; i++) o[i] = 0xFF000000UL; unpack(o, reg, n); return; }
    { const int w = t->tex->lev[0][0].w, h = t->tex->lev[0][0].h; if (bits == 16) for (i = 0; i < n; i++) { U[i] = u[i] * w; V[i] = v[i] * h; } else for (i = 0; i < n; i++) { U[i] = u[i] * w * 16; V[i] = v[i] * h * 16; } }
    rx_sample_at(r, s, U, V, o, n); unpack(o, reg, n);
}

/* ---- a piece ------------------------------------------------------------------------------- */
static const int *side(const PSRC *s, int k, int c, int n)               /* the row of numbers a source gives for channel c */
{
    const int *p = g_p[s->reg][s->sw[c]]; int *o = g_m[k][c], i;
    switch (s->mod) {
    case 0: return p;
    case 1: for (i = 0; i < n; i++) o[i] = -p[i]; break;
    case 2: for (i = 0; i < n; i++) o[i] = p[i] - ONE / 2; break; case 3: for (i = 0; i < n; i++) o[i] = ONE / 2 - p[i]; break;
    case 4: for (i = 0; i < n; i++) o[i] = p[i] * 2 - ONE; break; case 5: for (i = 0; i < n; i++) o[i] = ONE - p[i] * 2; break;
    case 6: for (i = 0; i < n; i++) o[i] = ONE - p[i]; break;
    case 7: for (i = 0; i < n; i++) o[i] = p[i] * 2; break; case 8: for (i = 0; i < n; i++) o[i] = p[i] * -2; break;
    default: return p;
    }
    return o;
}
static int bem(const RXSTG *t, int k) { return rx_f2i(t->bem[k] * ONE); }
/* the colour of n pixels; kill[i] = 0: this one is not drawn */
const DWORD *rx_ps_run(RXRS *r, const void *q, const DWORD *dif, const DWORD *spc, int n, BYTE *kill, int *killed)
{
    static DWORD out[MAXN]; const RXPS *p = (const RXPS *)q; int k, i, c, x; ROW *held = NULL; int hreg = 0, hmask = 0; static ROW pad[3];
    *killed = 0; if (n > MAXN) n = MAXN;         /* (never: see span() and rx_fix_run()) */
    if (p->regs & 1) unpack(dif, P_V, n);
    if (p->regs & 2) { unpack(spc, P_V + 1, n); if (p->regs & 4) { int v = r->I[r->asa], d = r->J[r->asa]; int *a = g_p[P_V + 1][3]; for (i = 0; i < n; i++, v += d) a[i] = muls(v, 1053, 22); } }          /* 255 in 16.16 -> 4096 */
    for (k = 0; k < p->n; k++) {
        const PINS *I = &p->i[k]; const int m = I->mask, sh = I->shift; const int *a, *b, *e; int *d; int dst = I->dst;
        if (I->both) { hreg = dst; hmask = m; dst = P_TMP; }
        switch (I->op) {
        case SH_TEX: {                           /* a texture along the line, or (1.4, second phase) at a place from a register */
            if (I->set != 0xFF) { unpack(rx_sample(r, I->clamp, n), dst, n); break; }
            a = side(&I->s[0], 0, 0, n); b = side(&I->s[0], 0, 1, n);
            if (I->s[0].mod == 9 || I->s[0].mod == 10) { e = g_p[I->s[0].reg][2]; for (i = 0; i < n; i++) { int z = e[i] ? e[i] : 1; g_m[1][0][i] = mdiv(a[i], ONE, z); g_m[1][1][i] = mdiv(b[i], ONE, z); } a = g_m[1][0]; b = g_m[1][1]; }
            lookup(r, I->clamp, a, b, 12, dst, n); break; }
        case SH_TEXCOORD:                        /* the coordinates themselves: 0..1 in 1.1 to 1.3, as they are in 1.4 */
            for (c = 0; c < 4; c++) if (m >> c & 1) {
                d = g_p[dst][c]; if (c == 3) { for (i = 0; i < n; i++) d[i] = ONE; continue; }
                x = r->raw[I->set] + c; { int v = r->I[x]; const int w = r->J[x]; for (i = 0; i < n; i++, v += w) { int q = v >> 4; d[i] = I->sat ? q < 0 ? 0 : q > ONE ? ONE : q : q < -8 * ONE ? -8 * ONE : q > 8 * ONE ? 8 * ONE : q; } }
                if (I->s[0].mod == 9 || I->s[0].mod == 10) { int z = r->raw[I->set] + 2, v = r->I[z]; const int w = r->J[z]; if (c < 2) for (i = 0; i < n; i++, v += w) { int q = v >> 4; d[i] = mdiv(d[i], ONE, q ? q : 1); } }
            }
            break;
        case SH_TEXKILL:
            for (c = 0; c < 3; c++) {
                if (I->set != 0xFF) { int v; x = r->raw[I->set] + c; v = r->I[x]; for (i = 0; i < n; i++, v += r->J[x]) if (v < 0 && kill[i]) { kill[i] = 0; ++*killed; } }
                else { a = g_p[I->dst][c]; for (i = 0; i < n; i++) if (a[i] < 0 && kill[i]) { kill[i] = 0; ++*killed; } }
            }
            break;
        case SH_TEXREG2AR: lookup(r, I->clamp, g_p[I->s[0].reg][3], g_p[I->s[0].reg][0], 12, dst, n); break;
        case SH_TEXREG2GB: lookup(r, I->clamp, g_p[I->s[0].reg][1], g_p[I->s[0].reg][2], 12, dst, n); break;
        case SH_TEXREG2RGB: lookup(r, I->clamp, g_p[I->s[0].reg][0], g_p[I->s[0].reg][1], 12, dst, n); break;
        case SH_TEXBEM: case SH_TEXBEML: {       /* its own coordinates, moved by the bump map's two values */
            const RXSTG *t = &r->s[I->clamp]; const int m00 = bem(t, 0), m01 = bem(t, 1), m10 = bem(t, 2), m11 = bem(t, 3); static int U[MAXN], V[MAXN]; static DWORD o[MAXN];
            if (!t->tex || t->tex->nface == 6) { for (i = 0; i < n; i++) o[i] = 0xFF000000UL; unpack(o, dst, n); break; }
            { const int at = r->at[t->set], w = t->tex->lev[0][0].w, h = t->tex->lev[0][0].h; int u = r->I[at], v = r->I[at + 1]; a = side(&I->s[0], 0, 0, n); b = side(&I->s[0], 0, 1, n);
              for (i = 0; i < n; i++, u += r->J[at], v += r->J[at + 1]) { U[i] = u + ((a[i] * m00 + b[i] * m10) >> 12) * w * 16; V[i] = v + ((a[i] * m01 + b[i] * m11) >> 12) * h * 16; } }
            rx_sample_at(r, I->clamp, U, V, o, n); unpack(o, dst, n);
            if (I->op == SH_TEXBEML) { const int ls = bem(t, 4), lo = bem(t, 5); e = g_p[I->s[0].reg][2]; for (c = 0; c < 3; c++) { d = g_p[dst][c]; for (i = 0; i < n; i++) { int l = (e[i] * ls >> 12) + lo; l = l < 0 ? 0 : l > ONE ? ONE : l; d[i] = d[i] * l >> 12; } } }
            break; }
        case SH_TEXM3X2PAD: case SH_TEXM3X3PAD: case SH_TEXM3X2TEX: case SH_TEXM3X3TEX: case SH_TEXM3X3: case SH_TEXM3X3SPEC: case SH_TEXM3X3VSPEC: case SH_TEXDP3: case SH_TEXDP3TEX: case SH_TEXM3X2DEPTH: {          /* a row of a matrix (the coordinates) times a vector */
            const int row = I->op == SH_TEXM3X2PAD || I->op == SH_TEXDP3 || I->op == SH_TEXDP3TEX ? 0 : I->op == SH_TEXM3X2TEX || I->op == SH_TEXM3X2DEPTH ? 1 : I->op == SH_TEXM3X3PAD ? I->sat : 2; int g = r->raw[I->set], v0 = r->I[g], v1 = r->I[g + 1], v2 = r->I[g + 2]; const int d0 = r->J[g], d1 = r->J[g + 1], d2 = r->J[g + 2];
            a = side(&I->s[0], 0, 0, n); b = side(&I->s[0], 0, 1, n); e = side(&I->s[0], 0, 2, n); d = pad[row];
            for (i = 0; i < n; i++, v0 += d0, v1 += d1, v2 += d2) d[i] = muls(v0, a[i], 12) + muls(v1, b[i], 12) + muls(v2, e[i], 12);         /* 16.16 */
            if (I->op == SH_TEXDP3) { for (i = 0; i < n; i++) { x = pad[0][i] >> 4; g_p[dst][0][i] = g_p[dst][1][i] = g_p[dst][2][i] = g_p[dst][3][i] = x; } break; }
            if (I->op == SH_TEXDP3TEX) { memset(pad[1], 0, n * 4); lookup(r, I->clamp, pad[0], pad[1], 16, dst, n); break; }
            if (I->op == SH_TEXM3X2TEX) { lookup(r, I->clamp, pad[0], pad[1], 16, dst, n); break; }
            if (I->op == SH_TEXM3X3) { for (c = 0; c < 3; c++) for (i = 0; i < n; i++) g_p[dst][c][i] = pad[c][i] >> 4; for (i = 0; i < n; i++) g_p[dst][3][i] = ONE; break; }
            if (I->op == SH_TEXM3X3TEX || I->op == SH_TEXM3X3SPEC || I->op == SH_TEXM3X3VSPEC) {
                static DWORD o[MAXN];
                for (i = 0; i < n; i++) {
                    float nx = pad[0][i] * (1.0f / 65536), ny = pad[1][i] * (1.0f / 65536), nz = pad[2][i] * (1.0f / 65536);
                    if (I->op != SH_TEXM3X3TEX) {        /* the eye's ray reflected: 2 (N.E) / (N.N) N - E */
                        float ex, ey, ez, l = nx * nx + ny * ny + nz * nz, f;
                        if (I->op == SH_TEXM3X3SPEC) { ex = g_p[I->s[1].reg][0][i] * (1.0f / ONE); ey = g_p[I->s[1].reg][1][i] * (1.0f / ONE); ez = g_p[I->s[1].reg][2][i] * (1.0f / ONE); }
                        else { int w0 = r->raw[I->set - 2] + 3, w1 = r->raw[I->set - 1] + 3, w2 = r->raw[I->set] + 3; ex = (r->I[w0] + r->J[w0] * i) * (1.0f / 65536); ey = (r->I[w1] + r->J[w1] * i) * (1.0f / 65536); ez = (r->I[w2] + r->J[w2] * i) * (1.0f / 65536); }
                        f = l > 0 ? 2 * (nx * ex + ny * ey + nz * ez) / l : 0; nx = f * nx - ex; ny = f * ny - ey; nz = f * nz - ez;
                    }
                    o[i] = rx_sample_dir(r, I->clamp, nx, ny, nz);
                }
                unpack(o, dst, n);
            }
            break; }
        case SH_TEXDEPTH: break;                 /* (refused when the shader is made) */
        case SH_DP3: case SH_DP4: {
            int *z = g_m[2][3];
            a = side(&I->s[0], 0, 0, n); b = side(&I->s[1], 1, 0, n); for (i = 0; i < n; i++) z[i] = a[i] * b[i];
            for (c = 1; c < (I->op == SH_DP3 ? 3 : 4); c++) { a = side(&I->s[0], 0, c, n); b = side(&I->s[1], 1, c, n); for (i = 0; i < n; i++) z[i] += a[i] * b[i]; }
            for (i = 0; i < n; i++) z[i] >>= 12;
            for (c = 0; c < 4; c++) if (m >> c & 1) memcpy(g_p[dst][c], z, n * 4);
            break; }
        case SH_BEM: {
            const RXSTG *t = &r->s[I->clamp]; const int m00 = bem(t, 0), m01 = bem(t, 1), m10 = bem(t, 2), m11 = bem(t, 3); const int *f = side(&I->s[0], 0, 0, n), *g = side(&I->s[0], 0, 1, n); a = side(&I->s[1], 1, 0, n); b = side(&I->s[1], 1, 1, n);
            for (i = 0; i < n; i++) { int u = f[i] + ((a[i] * m00 + b[i] * m10) >> 12), v = g[i] + ((a[i] * m01 + b[i] * m11) >> 12); g_p[dst][0][i] = u; g_p[dst][1][i] = v; }
            break; }
        default: {
            static ROW t[4]; int *o[4]; const int own = I->both ? 0 : 1; (void)own;
            for (c = 0; c < 4; c++) if (m >> c & 1) {
                d = o[c] = I->s[0].reg == dst || I->s[1].reg == dst || I->s[2].reg == dst ? t[c] : g_p[dst][c];         /* (a swizzled source may be the destination) */
                a = side(&I->s[0], 0, c, n);
                switch (I->op) {
                case SH_MOV: if (a != d) memcpy(d, a, n * 4); break;
                case SH_ADD: b = side(&I->s[1], 1, c, n); for (i = 0; i < n; i++) d[i] = a[i] + b[i]; break;
                case SH_SUB: b = side(&I->s[1], 1, c, n); for (i = 0; i < n; i++) d[i] = a[i] - b[i]; break;
                case SH_MUL: b = side(&I->s[1], 1, c, n); for (i = 0; i < n; i++) d[i] = a[i] * b[i] >> 12; break;
                case SH_MAD: b = side(&I->s[1], 1, c, n); e = side(&I->s[2], 2, c, n); for (i = 0; i < n; i++) d[i] = (a[i] * b[i] >> 12) + e[i]; break;
                case SH_LRP: b = side(&I->s[1], 1, c, n); e = side(&I->s[2], 2, c, n); for (i = 0; i < n; i++) d[i] = (a[i] * (b[i] - e[i]) >> 12) + e[i]; break;
                case SH_CND: b = side(&I->s[1], 1, c, n); e = side(&I->s[2], 2, c, n); for (i = 0; i < n; i++) d[i] = a[i] > ONE / 2 ? b[i] : e[i]; break;
                case SH_CMP: b = side(&I->s[1], 1, c, n); e = side(&I->s[2], 2, c, n); for (i = 0; i < n; i++) d[i] = a[i] >= 0 ? b[i] : e[i]; break;
                default: break;
                }
            }
            for (c = 0; c < 4; c++) if (m >> c & 1 && o[c] == t[c]) memcpy(g_p[dst][c], t[c], n * 4);
            }
        }
        if (I->op < SH_TEXCOORD || I->op == SH_CND || I->op == SH_CMP || I->op == SH_BEM) {
            if (sh || I->sat || I->clamp == 0xFE) for (c = 0; c < 4; c++) if (m >> c & 1) {
                const int lo = I->sat ? 0 : -8 * ONE, hi = I->sat ? ONE : 8 * ONE; d = g_p[dst][c];
                if (sh > 0) for (i = 0; i < n; i++) { x = d[i] << sh; d[i] = x < lo ? lo : x > hi ? hi : x; } else for (i = 0; i < n; i++) { x = d[i] >> -sh; d[i] = x < lo ? lo : x > hi ? hi : x; }
            }
        }
        if (held) { for (c = 0; c < 4; c++) if (hmask >> c & 1) memcpy(g_p[hreg][c], held[c], n * 4); held = NULL; }
        if (I->both) held = g_p[P_TMP];
    }
    { const int *a = g_p[P_R][3], *b = g_p[P_R][2], *g = g_p[P_R][1], *e = g_p[P_R][0];
#define BYT(v) ((x = (v)) <= 0 ? 0UL : x >= ONE ? 255UL : (DWORD)(x * 255 + ONE / 2) >> 12)
      for (i = 0; i < n; i++) { DWORD v = BYT(b[i]); v |= BYT(g[i]) << 8; v |= BYT(e[i]) << 16; v |= BYT(a[i]) << 24; out[i] = v; } }
    return out;
}
/* before a draw call: the constants */
void rx_ps_begin(const void *q, const float (*pc)[4])
{
    const RXPS *p = (const RXPS *)q; int k, c, i;
    if (!g_un[255]) for (i = 0; i < 256; i++) g_un[i] = (i << 4) + (i >> 4) + (i >> 7);
    for (k = 0; k < 8; k++) if (p->cuse >> k & 1) for (c = 0; c < 4; c++) { float v = p->cdef[k] ? p->c[k][c] : pc[k][c]; int w = rx_f2i((v < -1 ? -1 : v > 1 ? 1 : v) * ONE); for (i = 0; i < MAXN; i++) g_p[P_C + k][c][i] = w; }
}
/* what it takes from the triangle: v0 1, v1 2, v1.a 4; look, set, proj, raw as above */
int rx_ps_needs(const void *q, const BYTE **look, const BYTE **set, const BYTE **proj, const BYTE **raw) { const RXPS *p = (const RXPS *)q; *look = p->look; *set = p->set; *proj = p->proj; *raw = p->raw; return p->regs; }

/* ---- making one from its tokens --------------------------------------------------------------- */
static int preg(const SHREG *r) { switch (r->type) { case SR_TEMP: return P_R + r->num; case SR_TEXTURE: return P_T + r->num; case SR_INPUT: return P_V + (r->num & 1); default: return P_C + (r->num & 7); } }
void *rx_ps_make(const DWORD *fn, int n)
{
    RXPS *p; SHI o; int at, l, k, c, phase = 0, two = 0, pads = 0, pend = -1; const int v = SH_VER(fn[0]); float hi[P_REGS];
    if (v > 0x104 || (p = (RXPS *)rx_alloc(sizeof *p)) == NULL) return NULL;
    p->ver = v; for (k = 0; k < P_REGS; k++) hi[k] = 1; for (k = 0; k < 8; k++) p->set[k] = (BYTE)k;
    for (at = 1; at < n; at += l) { l = rx_sh_ins(fn[0], fn + at, n - at, &o); if (!l) break; if (o.op == SH_PHASE) two = 1; }
    for (at = 1; at < n; at += l) {
        PINS *I = &p->i[p->n]; float a, b, e, h;
        l = rx_sh_ins(fn[0], fn + at, n - at, &o); if (!l) goto no;
        if (o.op == SH_END) break;
        if (o.op == SH_NOP || o.op == SH_COMMENT) continue;
        if (o.op == SH_PHASE) { phase = 1; continue; }
        if (o.op == SH_DEF) { k = o.d.num & 7; p->cdef[k] = 1; memcpy(p->c[k], o.def.f, 16); continue; }
        if (p->n >= 32) goto no;
        if (o.op == SH_TEXDEPTH || o.op == SH_TEXM3X2DEPTH) { rx_once("a pixel shader that writes depth"); goto no; }
        memset(I, 0, sizeof *I); I->op = o.op; I->mask = o.d.mask; I->sat = (BYTE)(o.d.mod & 1); I->shift = (signed char)(o.d.shift & 8 ? (int)o.d.shift - 16 : o.d.shift); I->set = 0xFF; I->dst = (BYTE)preg(&o.d);
        for (k = 0; k < 3; k++) I->s[k].reg = 0xFF;
        for (k = 0; k < o.ns && k < 3; k++) {
            const SHREG *s = &o.s[k]; I->s[k].reg = (BYTE)preg(s); I->s[k].mod = s->mod; memcpy(I->s[k].sw, s->sw, 4);
            if (s->type == SR_CONST) p->cuse |= (WORD)(1 << (s->num & 7));
            if (s->type == SR_INPUT) { p->regs |= (WORD)(1 << (s->num & 1)); if (s->num & 1) for (c = 0; c < 4; c++) if (o.d.mask >> c & 1 && s->sw[c] == 3) p->regs |= 4; }
        }
        /* textures: which stage, which coordinates */
        k = o.d.num & 7; I->clamp = (BYTE)k;
        switch (o.op) {
        case SH_TEX:
            if (v < 0x104) { I->set = (BYTE)k; p->look[k] = 1; }
            else if (o.s[0].type == SR_TEXTURE) { I->set = (BYTE)k; p->look[k] = 1; p->set[k] = (BYTE)o.s[0].num; if (o.s[0].mod == 9 || o.s[0].mod == 10) p->proj[k] = (BYTE)(o.s[0].mod == 9 ? 3 : 4); }
            else p->look[k] |= 2;
            break;
        case SH_TEXCOORD: I->set = (BYTE)(v < 0x104 ? k : o.s[0].num); I->sat = v < 0x104; if (p->raw[I->set] < 3) p->raw[I->set] = 3; if (v < 0x104) { p->look[k] |= 0; I->s[0].mod = 0; } break;
        case SH_TEXKILL: if (o.d.type == SR_TEXTURE) { I->set = (BYTE)k; if (p->raw[k] < 3) p->raw[k] = 3; } I->mask = 0; break;
        case SH_TEXBEM: case SH_TEXBEML: p->look[k] |= 5; break;
        case SH_TEXREG2AR: case SH_TEXREG2GB: case SH_TEXREG2RGB: p->look[k] |= 2; break;
        case SH_TEXM3X2PAD: case SH_TEXM3X3PAD: I->set = (BYTE)k; if (p->raw[k] < 3) p->raw[k] = 3; I->sat = (BYTE)(o.op == SH_TEXM3X3PAD ? pads & 1 : 0); pads++; break;
        case SH_TEXM3X2TEX: case SH_TEXM3X3TEX: case SH_TEXM3X3SPEC: case SH_TEXDP3TEX: I->set = (BYTE)k; if (p->raw[k] < 3) p->raw[k] = 3; p->look[k] |= 2; pads = 0; break;
        case SH_TEXM3X3VSPEC: if (k < 2) goto no; I->set = (BYTE)k; p->raw[k] = p->raw[k - 1] = p->raw[k - 2] = 4; p->look[k] |= 2; pads = 0; break;
        case SH_TEXM3X3: case SH_TEXDP3: I->set = (BYTE)k; if (p->raw[k] < 3) p->raw[k] = 3; pads = 0; break;
        case SH_BEM: I->clamp = (BYTE)k; break;
        default:
            /* how large can the result be?  Only what may leave -8..8 has to be cut. */
            a = I->s[0].reg < P_REGS ? hi[I->s[0].reg] * (I->s[0].mod == 7 || I->s[0].mod == 8 ? 2 : I->s[0].mod == 4 || I->s[0].mod == 5 ? 3 : I->s[0].mod == 6 || I->s[0].mod == 2 || I->s[0].mod == 3 ? 2 : 1) : 0;
            b = I->s[1].reg < P_REGS ? hi[I->s[1].reg] * (I->s[1].mod > 1 ? 3 : 1) : 0; e = I->s[2].reg < P_REGS ? hi[I->s[2].reg] * (I->s[2].mod > 1 ? 3 : 1) : 0;
            switch (o.op) { case SH_MOV: h = a; break; case SH_ADD: case SH_SUB: h = a + b; break; case SH_MUL: h = a * b; break; case SH_MAD: h = a * b + e; break; case SH_DP3: h = 3 * a * b; break; case SH_DP4: h = 4 * a * b; break; case SH_LRP: h = a * (b + e) + e; break; default: h = b > e ? b : e; }
            if (I->shift > 0) h *= (float)(1 << I->shift);
            I->clamp = 0; if (h > 8) { I->clamp = 0xFE; h = 8; } if (I->sat) h = 1;
            if (h > hi[I->dst] || I->mask == 15) hi[I->dst] = h;
            if (v < 0x104 && o.op == SH_CND) for (c = 0; c < 4; c++) I->s[0].sw[c] = 3;                 /* (r0.a decides) */
        }
        if (o.op == SH_TEXCOORD && v == 0x104) hi[I->dst] = 8;
        (void)phase; (void)two;
        if (o.co && pend >= 0) { const PINS *q = &p->i[p->n]; for (k = 0; k < 3; k++) if (q->s[k].reg == p->i[pend].dst) p->i[pend].both = 1; }
        pend = p->n; p->n++;
    }
    return p;
no: rx_free(p); return NULL;
}
