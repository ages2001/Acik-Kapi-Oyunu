/*
 * dxtnl.c - RetroExtender DirectX: vertices - fetch, transform, light, clip
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Direct3D's fixed-function geometry: world matrices with vertex blending,
 * up to 64 lights, fog, texture coordinate generation and transforms, user
 * clip planes.  The vertices of a draw call are done once each, then the
 * triangles go to the rasteriser (dxras.c).
 */
#include <stddef.h>
#include <math.h>
#include "dxd3d.h"
#include "dxfix.h"
#include "dxsh.h"

/* ---- matrices (row vectors: v * M) ----------------------------------------- */
#define MM(a, r, c) (((const float *)(a))[(r) * 4 + (c)])
void rx_mmul(D3DMATRIX *o, const D3DMATRIX *a, const D3DMATRIX *b)
{
    float t[16]; int i, j;
    for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) t[i * 4 + j] = MM(a, i, 0) * MM(b, 0, j) + MM(a, i, 1) * MM(b, 1, j) + MM(a, i, 2) * MM(b, 2, j) + MM(a, i, 3) * MM(b, 3, j);
    memcpy(o, t, sizeof t);
}
int rx_minv(const D3DMATRIX *m, D3DMATRIX *o)
{
    double a[4][8]; int i, j, k;
    for (i = 0; i < 4; i++) for (j = 0; j < 8; j++) a[i][j] = j < 4 ? MM(m, i, j) : (j - 4 == i);
    for (i = 0; i < 4; i++) {
        int p = i; double d, q;
        for (k = i + 1; k < 4; k++) if (fabs(a[k][i]) > fabs(a[p][i])) p = k;
        if (fabs(a[p][i]) < 1e-30) return 0;
        if (p != i) for (j = 0; j < 8; j++) { q = a[i][j]; a[i][j] = a[p][j]; a[p][j] = q; }
        d = 1.0 / a[i][i]; for (j = 0; j < 8; j++) a[i][j] *= d;
        for (k = 0; k < 4; k++) if (k != i) { q = a[k][i]; if (q != 0) for (j = 0; j < 8; j++) a[k][j] -= q * a[i][j]; }
    }
    for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) ((float *)o)[i * 4 + j] = (float)a[i][j + 4];
    return 1;
}
static void xf4(const D3DMATRIX *m, float x, float y, float z, float w, float *o)
{
    o[0] = x * MM(m, 0, 0) + y * MM(m, 1, 0) + z * MM(m, 2, 0) + w * MM(m, 3, 0);
    o[1] = x * MM(m, 0, 1) + y * MM(m, 1, 1) + z * MM(m, 2, 1) + w * MM(m, 3, 1);
    o[2] = x * MM(m, 0, 2) + y * MM(m, 1, 2) + z * MM(m, 2, 2) + w * MM(m, 3, 2);
    o[3] = x * MM(m, 0, 3) + y * MM(m, 1, 3) + z * MM(m, 2, 3) + w * MM(m, 3, 3);
}
static void xf3(const D3DMATRIX *m, const float *v, float *o)          /* a direction */
{
    float x = v[0], y = v[1], z = v[2];
    o[0] = x * MM(m, 0, 0) + y * MM(m, 1, 0) + z * MM(m, 2, 0);
    o[1] = x * MM(m, 0, 1) + y * MM(m, 1, 1) + z * MM(m, 2, 1);
    o[2] = x * MM(m, 0, 2) + y * MM(m, 1, 2) + z * MM(m, 2, 2);
}
static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void norm3(float *v) { float l = dot3(v, v); if (l > 0) { l = 1.0f / (float)sqrt(l); v[0] *= l; v[1] *= l; v[2] *= l; } }

/* ---- vertex formats ---------------------------------------------------------- */
int rx_fvf_decl(DWORD f, D3DVERTEXELEMENT9 *e)
{
    int n = 0, i, o = 0, b = 0, nt = (int)((f & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT);
#define EL(ty, us, ix, sz) { e[n].Stream = 0; e[n].Offset = (WORD)o; e[n].Type = (BYTE)(ty); e[n].Method = 0; e[n].Usage = (BYTE)(us); e[n].UsageIndex = (BYTE)(ix); n++; o += sz; }
    switch (f & 0x400E) {                        /* D3DFVF_POSITION_MASK */
    case D3DFVF_XYZ: EL(2, 0, 0, 12) break;
    case D3DFVF_XYZRHW: EL(3, 9, 0, 16) break;
    case D3DFVF_XYZW: EL(3, 0, 0, 16) break;
    case D3DFVF_XYZB1: b = 1; break; case D3DFVF_XYZB2: b = 2; break; case D3DFVF_XYZB3: b = 3; break;
    case D3DFVF_XYZB4: b = 4; break; case D3DFVF_XYZB5: b = 5; break;
    default: break;
    }
    if (b) {
        int ix = (f & (D3DFVF_LASTBETA_UBYTE4 | D3DFVF_LASTBETA_D3DCOLOR)) != 0 || b == 5;
        EL(2, 0, 0, 12)
        if (b - ix > 0) EL(b - ix - 1, 1, 0, (b - ix) * 4)
        if (ix) EL((f & D3DFVF_LASTBETA_D3DCOLOR) ? 4 : 5, 2, 0, 4)
    }
    if (f & D3DFVF_NORMAL) EL(2, 3, 0, 12)
    if (f & D3DFVF_PSIZE) EL(0, 4, 0, 4)
    if (f & D3DFVF_DIFFUSE) EL(4, 10, 0, 4)
    if (f & D3DFVF_SPECULAR) EL(4, 10, 1, 4)
    for (i = 0; i < nt && i < 8; i++) {
        static const int dim[4] = { 2, 3, 4, 1 }; int k = dim[(f >> (16 + i * 2)) & 3];
        EL(k - 1, 5, i, k * 4)
    }
#undef EL
    return n;
}
static const BYTE g_esz[18] = { 4, 8, 12, 16, 4, 4, 4, 8, 4, 4, 8, 4, 8, 4, 4, 4, 8, 0 };       /* bytes of each D3DDECLTYPE */
UINT rx_fvf_size(DWORD f)
{
    D3DVERTEXELEMENT9 e[24]; int n = rx_fvf_decl(f, e);
    return n ? e[n - 1].Offset + g_esz[e[n - 1].Type] : 0;
}
static float half(WORD h)
{
    int s = h >> 15, e = (h >> 10) & 31, m = h & 1023; float f = e ? (float)ldexp(1024.0 + m, e - 25) : (float)ldexp((double)m, -24);
    return s ? -f : f;
}
static void get(const BYTE *p, int ty, float *o)                       /* one element as four floats, (0,0,0,1) where it has none */
{
    const float *f = (const float *)p; const short *s = (const short *)p; const WORD *u = (const WORD *)p; DWORD v;
    o[0] = o[1] = o[2] = 0; o[3] = 1;
    switch (ty) {
    case 3: o[3] = f[3]; case 2: o[2] = f[2]; case 1: o[1] = f[1]; case 0: o[0] = f[0]; break;
    case 4: v = *(const DWORD *)p; o[0] = ((v >> 16) & 0xFF) / 255.0f; o[1] = ((v >> 8) & 0xFF) / 255.0f; o[2] = (v & 0xFF) / 255.0f; o[3] = (v >> 24) / 255.0f; break;
    case 5: o[0] = p[0]; o[1] = p[1]; o[2] = p[2]; o[3] = p[3]; break;
    case 6: o[0] = s[0]; o[1] = s[1]; break;
    case 7: o[0] = s[0]; o[1] = s[1]; o[2] = s[2]; o[3] = s[3]; break;
    case 8: o[0] = p[0] / 255.0f; o[1] = p[1] / 255.0f; o[2] = p[2] / 255.0f; o[3] = p[3] / 255.0f; break;
    case 9: o[0] = s[0] / 32767.0f; o[1] = s[1] / 32767.0f; break;
    case 10: o[0] = s[0] / 32767.0f; o[1] = s[1] / 32767.0f; o[2] = s[2] / 32767.0f; o[3] = s[3] / 32767.0f; break;
    case 11: o[0] = u[0] / 65535.0f; o[1] = u[1] / 65535.0f; break;
    case 12: o[0] = u[0] / 65535.0f; o[1] = u[1] / 65535.0f; o[2] = u[2] / 65535.0f; o[3] = u[3] / 65535.0f; break;
    case 13: v = *(const DWORD *)p; o[0] = (float)(v & 1023); o[1] = (float)((v >> 10) & 1023); o[2] = (float)((v >> 20) & 1023); break;
    case 14: v = *(const DWORD *)p; o[0] = (float)((long)(v << 22) >> 22) / 511.0f; o[1] = (float)((long)(v << 12) >> 22) / 511.0f; o[2] = (float)((long)(v << 2) >> 22) / 511.0f; break;
    case 15: o[0] = half(u[0]); o[1] = half(u[1]); break;
    case 16: o[0] = half(u[0]); o[1] = half(u[1]); o[2] = half(u[2]); o[3] = half(u[3]); break;
    default: break;
    }
}

/* ---- what a draw call needs, worked out once ---------------------------------- */

typedef struct {
    const BYTE *p; UINT st; int ty;             /* p NULL: the vertex has none */
} VEL;
typedef struct {
    int rhw; VEL pos, wgt, idx, nrm, psz, dif, spc, tc[8];
    D3DMATRIX wv[4], wvp, nm; int nblend, nw, indexed;
    int light, spec, ncam;
    float amb[3]; int cv, sd, ss, sa, se;       /* material colours: 0 material, 1 diffuse, 2 specular of the vertex */
    int fog; float fs, fe, fd;                  /* fog per vertex: 0 no, 1 exp, 2 exp2, 3 linear, 4 the specular alpha; + 8 by distance */
    int nst, tci[8], ts[8], ttf[8]; int needcam, needn;
    int nplane; float plane[6][4]; float gx, gy;
    int sm; UINT first; const RXV *vc; const float *vp;                 /* a vertex shader 3.0 (dxsm.c): all vertices are done already, from number first on */
    int vs, nin; struct { VEL e; float *to; } in[16];                    /* a vertex shader: its inputs */
    int nl; const D3DLIGHT9 *l[RX_LIGHTS]; float lp[RX_LIGHTS][3], ld[RX_LIGHTS][3];       /* (from here on not cleared) */
} TNL;

static void pick(const RXDEV *d, const RXSRC *s, TNL *t)
{
    int i;
    if (!d->s.decl) return;
    for (i = 0; i < d->s.decl->n; i++) {
        const D3DVERTEXELEMENT9 *e = &d->s.decl->e[i]; VEL v;
        if (e->Stream >= 16 || !s->p[e->Stream]) continue;
        v.p = s->p[e->Stream] + e->Offset; v.st = s->stride[e->Stream]; v.ty = e->Type;
        switch (e->Usage) {
        case 0: if (!e->UsageIndex) t->pos = v; break;
        case 9: if (!e->UsageIndex) { t->pos = v; t->rhw = 1; } break;
        case 1: t->wgt = v; break; case 2: t->idx = v; break; case 3: if (!e->UsageIndex) t->nrm = v; break; case 4: t->psz = v; break;
        case 10: if (e->UsageIndex == 0) t->dif = v; else if (e->UsageIndex == 1) t->spc = v; break;
        case 5: if (e->UsageIndex < 8) t->tc[e->UsageIndex] = v; break;
        default: break;
        }
    }
}
#define RS(n) (d->s.rs[n])
static float asf(DWORD v) { union { DWORD d; float f; } u; u.d = v; return u.f; }
static void setup(RXDEV *d, const RXSRC *src, TNL *t)
{
    const RXSTATE *s = &d->s; int i, j, vb = (int)RS(D3DRS_VERTEXBLEND); D3DMATRIX inv;
    memset(t, 0, offsetof(TNL, l));
    pick(d, src, t);
    if (s->vs) {                                 /* a vertex shader does all of it */
        signed char reg[64]; const RXDECL *e = s->decl;
        t->vs = 1; t->rhw = 0; t->sm = ((RXSH *)s->vs)->sm != NULL; if (t->sm) rx_sm_vbegin(d, ((RXSH *)s->vs)->sm, reg); else rx_vs_begin(d, ((RXSH *)s->vs)->prog, reg);
        for (i = 0; i < e->n && t->nin < 16; i++) if (reg[i] >= 0 && e->e[i].Stream < 16 && src->p[e->e[i].Stream]) { VEL *v = &t->in[t->nin].e; v->p = src->p[e->e[i].Stream] + e->e[i].Offset; v->st = src->stride[e->e[i].Stream]; v->ty = e->e[i].Type; t->in[t->nin++].to = t->sm ? rx_sm_vinput(reg[i], 0) : rx_vs_input(reg[i]); }
    }
    t->nst = d->r.ps || d->r.sm ? 8 : d->r.nst;
    /* textures: which coordinates, generated or transformed how */
    for (i = 0; i < t->nst; i++) {
        t->ts[i] = (int)(s->tss[i][D3DTSS_TEXCOORDINDEX] & 7); t->tci[i] = (int)(s->tss[i][D3DTSS_TEXCOORDINDEX] >> 16);
        t->ttf[i] = (int)s->tss[i][D3DTSS_TEXTURETRANSFORMFLAGS];
        if (!(d->r.setmask >> i & 1)) { t->ts[i] = -1; continue; }          /* no texture, or an earlier stage's */
        if (!t->rhw && t->tci[i]) { t->needcam = 1; if (t->tci[i] != 2) t->needn = 1; }
    }
    t->gx = 7000.0f / RX_MAX((float)s->vp.Width * 0.5f, 1.0f); t->gy = 7000.0f / RX_MAX((float)s->vp.Height * 0.5f, 1.0f);
    /* fog per vertex */
    if (RS(D3DRS_FOGENABLE) && d->r.fog == 1) {
        t->fog = (int)RS(D3DRS_FOGVERTEXMODE); if (t->rhw || t->fog < 1 || t->fog > 3) t->fog = 4;
        t->fs = asf(RS(D3DRS_FOGSTART)); t->fe = asf(RS(D3DRS_FOGEND)); t->fd = asf(RS(D3DRS_FOGDENSITY));
        if (t->fog != 4) { t->needcam = 1; if (RS(D3DRS_RANGEFOGENABLE)) t->fog |= 8; }
    }
    if (t->vs) {                                 /* clip planes are in its output's space */
        for (i = 0; i < 6; i++) if (RS(D3DRS_CLIPPLANEENABLE) & (1UL << i)) memcpy(t->plane[t->nplane++], s->clip[i], 16);
        t->needcam = t->needn = 0; return;
    }
    if (t->rhw) return;
    t->nblend = vb >= 1 && vb <= 3 ? vb + 1 : 1; t->nw = vb >= 1 && vb <= 3 ? vb : 0;
    t->indexed = RS(D3DRS_INDEXEDVERTEXBLENDENABLE) && t->idx.p && (t->nw || vb == 256);
    t->light = RS(D3DRS_LIGHTING) != 0; t->spec = t->light && RS(D3DRS_SPECULARENABLE);
    if (t->light) t->needcam = t->needn = 1;
    for (i = 0; i < 4 && i < t->nblend; i++) rx_mmul(&t->wv[i], &s->xf[RXXF_WORLD + i], &s->xf[RXXF_VIEW]);
    rx_mmul(&t->wvp, &t->wv[0], &s->xf[RXXF_PROJ]);
    /* normals: by the inverse transposed (only its direction counts when it is normalised) */
    t->nm = t->wv[0];
    if (t->needn && t->nblend == 1 && rx_minv(&t->wv[0], &inv)) for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) ((float *)&t->nm)[i * 4 + j] = MM(&inv, j, i);
    t->ncam = RS(D3DRS_NORMALIZENORMALS) != 0;
    if (t->light) {
        DWORD a = RS(D3DRS_AMBIENT);
        t->amb[0] = ((a >> 16) & 0xFF) / 255.0f; t->amb[1] = ((a >> 8) & 0xFF) / 255.0f; t->amb[2] = (a & 0xFF) / 255.0f;
        t->cv = RS(D3DRS_COLORVERTEX) != 0;
        t->sd = t->cv ? (int)RS(D3DRS_DIFFUSEMATERIALSOURCE) : 0; t->ss = t->cv ? (int)RS(D3DRS_SPECULARMATERIALSOURCE) : 0;
        t->sa = t->cv ? (int)RS(D3DRS_AMBIENTMATERIALSOURCE) : 0; t->se = t->cv ? (int)RS(D3DRS_EMISSIVEMATERIALSOURCE) : 0;
        for (i = 0; i < s->nlt; i++) if (s->lt[i].on) {
            const D3DLIGHT9 *l = &s->lt[i].l; float p[4];
            t->l[t->nl] = l;
            xf4(&s->xf[RXXF_VIEW], l->Position.x, l->Position.y, l->Position.z, 1, p); memcpy(t->lp[t->nl], p, 12);
            xf3(&s->xf[RXXF_VIEW], (const float *)&l->Direction, t->ld[t->nl]); norm3(t->ld[t->nl]);
            t->nl++;
        }
    }
    if (RS(D3DRS_CLIPPLANEENABLE)) {             /* world space -> clip space */
        D3DMATRIX vp; rx_mmul(&vp, &s->xf[RXXF_VIEW], &s->xf[RXXF_PROJ]);
        if (rx_minv(&vp, &inv)) for (i = 0; i < 6; i++) if (RS(D3DRS_CLIPPLANEENABLE) & (1UL << i)) {
            const float *c = s->clip[i]; float *o = t->plane[t->nplane++];
            for (j = 0; j < 4; j++) o[j] = c[0] * MM(&inv, j, 0) + c[1] * MM(&inv, j, 1) + c[2] * MM(&inv, j, 2) + c[3] * MM(&inv, j, 3);
        }
    }
}
static DWORD pack(const float *c)                /* b g r a, 0..255 */
{
    return (DWORD)rx_f2i(c[0]) | ((DWORD)rx_f2i(c[1]) << 8) | ((DWORD)rx_f2i(c[2]) << 16) | ((DWORD)rx_f2i(c[3]) << 24);
}
static float cl255(float v) { return v <= 0 ? 0 : v >= 1.0f ? 255.0f : v * 255.0f; }
static void lit(const TNL *t, const D3DMATERIAL9 *m, const RXDEV *d, const float *P, const float *N, const float *cd, const float *cs, float *D, float *S)
{
    const float *md = (const float *)&m->Diffuse, *ms = (const float *)&m->Specular, *ma = (const float *)&m->Ambient, *me = (const float *)&m->Emissive;
    float am[3], df[3], sp[3], V[3]; int i, k;
#define PICK(src, def) ((src) == 1 && cd ? cd : (src) == 2 && cs ? cs : (def))
    md = PICK(t->sd, md); ms = PICK(t->ss, ms); ma = PICK(t->sa, ma); me = PICK(t->se, me);
    for (k = 0; k < 3; k++) { am[k] = t->amb[k]; df[k] = 0; sp[k] = 0; }
    if (t->spec) { if (RS(D3DRS_LOCALVIEWER)) { V[0] = -P[0]; V[1] = -P[1]; V[2] = -P[2]; norm3(V); } else { V[0] = V[1] = 0; V[2] = -1; } }
    for (i = 0; i < t->nl; i++) {
        const D3DLIGHT9 *l = t->l[i]; float L[3], at = 1, nl, *ld = (float *)t->ld[i];
        const float *la = (const float *)&l->Ambient, *lf = (const float *)&l->Diffuse, *ls = (const float *)&l->Specular;
        if (l->Type == D3DLIGHT_DIRECTIONAL) { L[0] = -ld[0]; L[1] = -ld[1]; L[2] = -ld[2]; }
        else {
            float r2, r; L[0] = t->lp[i][0] - P[0]; L[1] = t->lp[i][1] - P[1]; L[2] = t->lp[i][2] - P[2];
            r2 = dot3(L, L); r = (float)sqrt(r2);
            if (r > l->Range) continue;
            at = l->Attenuation0 + l->Attenuation1 * r + l->Attenuation2 * r2; at = at > 0 ? 1.0f / at : 1.0f;
            if (r > 0) { r = 1.0f / r; L[0] *= r; L[1] *= r; L[2] *= r; }
            if (l->Type == D3DLIGHT_SPOT) {
                float rho = -dot3(L, ld), ci = (float)cos(l->Theta * 0.5), co = (float)cos(l->Phi * 0.5);
                if (rho <= co) continue;
                if (rho < ci) { float q = (rho - co) / (ci - co); at *= l->Falloff == 1.0f ? q : (float)pow(q, l->Falloff); }
            }
        }
        for (k = 0; k < 3; k++) am[k] += la[k] * at;
        nl = dot3(N, L);
        if (nl > 0) {
            for (k = 0; k < 3; k++) df[k] += lf[k] * nl * at;
            if (t->spec) {
                float H[3], nh; H[0] = L[0] + V[0]; H[1] = L[1] + V[1]; H[2] = L[2] + V[2]; norm3(H); nh = dot3(N, H);
                if (nh > 0 && m->Power > 0) { nh = (float)pow(nh, m->Power) * at; for (k = 0; k < 3; k++) sp[k] += ls[k] * nh; }
                else if (m->Power <= 0 && nh > 0) for (k = 0; k < 3; k++) sp[k] += ls[k] * at;
            }
        }
    }
    for (k = 0; k < 3; k++) { D[2 - k] = cl255(me[k] + ma[k] * am[k] + md[k] * df[k]); S[2 - k] = cl255(ms[k] * sp[k]); }
    D[3] = cl255(md[3]);
}
/* One vertex: where it is (part 1), what it looks like (part 2), or both (3).
 * Of a level's vertices more than half belong to triangles outside of the
 * picture or seen from behind; those never get to part 2. */
static void vertex(RXDEV *d, const TNL *t, UINT i, RXV *o, float *psize, int part)
{
    float p[4], c[4], N[3], cam[3], cd[4], cs[4], v[4]; int k, s; const DWORD *q; const int blend = t->nblend > 1 || t->indexed;
    if (t->vs) {
        if (part == 2) return;
        if (t->sm) { *o = t->vc[i - t->first]; *psize = t->vp[i - t->first]; return; }
        for (k = 0; k < t->nin; k++) get(t->in[k].e.p + t->in[k].e.st * i, t->in[k].e.ty, t->in[k].to);
        rx_vs_run(o, psize);
        for (s = 0; s < t->nst; s++) if (d->r.vproj[s]) { k = t->ttf[s] & 7; o->t[s][2] = o->t[s][k > 1 ? k - 1 : 3]; }
        return;
    }
    if (part == 1 && !blend) {
        get(t->pos.p + t->pos.st * i, t->pos.ty, p);
        if (t->psz.p) { get(t->psz.p + t->psz.st * i, t->psz.ty, v); *psize = v[0]; }
        if (t->rhw) { o->x = p[0]; o->y = p[1]; o->z = p[2]; o->q = p[3]; }
        else if (t->pos.ty == 2) {               /* (its w is 1) */
            const float *m = (const float *)&t->wvp;
            o->x = p[0] * m[0] + p[1] * m[4] + p[2] * m[8] + m[12]; o->y = p[0] * m[1] + p[1] * m[5] + p[2] * m[9] + m[13];
            o->z = p[0] * m[2] + p[1] * m[6] + p[2] * m[10] + m[14]; o->q = p[0] * m[3] + p[1] * m[7] + p[2] * m[11] + m[15];
        } else xf4(&t->wvp, p[0], p[1], p[2], p[3], &o->x);
        return;
    }
    cam[0] = cam[1] = cam[2] = 0; N[0] = N[1] = N[2] = 0;
    if (part != 2 || t->needcam || blend) get(t->pos.p + t->pos.st * i, t->pos.ty, p);
    if (t->psz.p && part != 2) { get(t->psz.p + t->psz.st * i, t->psz.ty, v); *psize = v[0]; }
    if (t->rhw) { if (part != 2) { o->x = p[0]; o->y = p[1]; o->z = p[2]; o->q = p[3]; } }
    else if (part != 2 || t->needcam || t->needn || blend) {
        if (t->needn && t->nrm.p) get(t->nrm.p + t->nrm.st * i, t->nrm.ty, v); else v[0] = v[1] = v[2] = 0;
        if (blend) {
            float w[4], ix[4], sum = 0, a[4], b[3], n[3]; memset(p + 3, 0, 4);
            w[0] = 1; ix[0] = 0; ix[1] = 1; ix[2] = 2; ix[3] = 3;
            if (t->wgt.p) get(t->wgt.p + t->wgt.st * i, t->wgt.ty, w);
            if (t->indexed) get(t->idx.p + t->idx.st * i, t->idx.ty == 4 ? 5 : t->idx.ty, ix);
            for (k = 0; k < t->nw; k++) sum += w[k];
            w[t->nw] = 1 - sum; b[0] = b[1] = b[2] = 0;
            for (k = 0; k < t->nblend; k++) {
                D3DMATRIX tmp; const D3DMATRIX *m = &t->wv[k];
                if (t->indexed) { rx_mmul(&tmp, &d->s.xf[RXXF_WORLD + ((int)ix[k] & 255)], &d->s.xf[RXXF_VIEW]); m = &tmp; }
                xf4(m, p[0], p[1], p[2], 1, a); b[0] += a[0] * w[k]; b[1] += a[1] * w[k]; b[2] += a[2] * w[k];
                if (t->needn) { xf3(m, v, n); N[0] += n[0] * w[k]; N[1] += n[1] * w[k]; N[2] += n[2] * w[k]; }
            }
            cam[0] = b[0]; cam[1] = b[1]; cam[2] = b[2];
            xf4(&d->s.xf[RXXF_PROJ], b[0], b[1], b[2], 1, c);
        } else {
            if (part != 2) xf4(&t->wvp, p[0], p[1], p[2], p[3], c);
            if (t->needcam) { float a[4]; xf4(&t->wv[0], p[0], p[1], p[2], p[3], a); cam[0] = a[0]; cam[1] = a[1]; cam[2] = a[2]; }
            if (t->needn) xf3(&t->nm, v, N);
        }
        if (t->ncam) norm3(N);
        if (part != 2) { o->x = c[0]; o->y = c[1]; o->z = c[2]; o->q = c[3]; }
    }
    if (part == 1) return;                       /* (blended: the work is done twice, but only for what is seen) */
    /* colours */
    if (t->light) {
        if (t->dif.p) get(t->dif.p + t->dif.st * i, t->dif.ty, cd);
        if (t->spc.p) get(t->spc.p + t->spc.st * i, t->spc.ty, cs);
        o->s[3] = t->spc.p ? cs[3] * 255.0f : 255.0f;
        { float f = o->s[3]; lit(t, &d->s.mat, d, cam, N, t->dif.p ? cd : NULL, t->spc.p ? cs : NULL, o->d, o->s); o->s[3] = f; }
        o->dc = pack(o->d);
    } else {
        if (!t->dif.p) { o->d[0] = o->d[1] = o->d[2] = o->d[3] = 255.0f; o->dc = 0xFFFFFFFFUL; }
        else if (t->dif.ty == 4) { DWORD w; q = (const DWORD *)(t->dif.p + t->dif.st * i); w = *q; o->dc = w; o->d[0] = (float)(w & 0xFF); o->d[1] = (float)((w >> 8) & 0xFF); o->d[2] = (float)((w >> 16) & 0xFF); o->d[3] = (float)(w >> 24); }
        else { get(t->dif.p + t->dif.st * i, t->dif.ty, cd); o->d[0] = cl255(cd[2]); o->d[1] = cl255(cd[1]); o->d[2] = cl255(cd[0]); o->d[3] = cl255(cd[3]); o->dc = pack(o->d); }
        if (!t->spc.p) { o->s[0] = o->s[1] = o->s[2] = 0; o->s[3] = 255.0f; }
        else { get(t->spc.p + t->spc.st * i, t->spc.ty, cs); o->s[0] = cl255(cs[2]); o->s[1] = cl255(cs[1]); o->s[2] = cl255(cs[0]); o->s[3] = cl255(cs[3]); }
    }
    o->sa = o->s[3];
    o->sc = (DWORD)rx_f2i(o->s[0]) | ((DWORD)rx_f2i(o->s[1]) << 8) | ((DWORD)rx_f2i(o->s[2]) << 16);
    if (t->fog && t->fog != 4) {
        float z = t->fog & 8 ? (float)sqrt(dot3(cam, cam)) : cam[2] < 0 ? -cam[2] : cam[2], f;
        switch (t->fog & 7) {
        case 3: f = t->fe != t->fs ? (t->fe - z) / (t->fe - t->fs) : 1; break;
        case 1: f = (float)exp(-z * t->fd); break;
        default: f = z * t->fd; f = (float)exp(-f * f);
        }
        o->s[3] = cl255(f);
    }
    /* texture coordinates, one set per stage */
    for (s = 0; s < t->nst; s++) {
        int n = 2, cnt = t->ttf[s] & 7, set = t->ts[s]; float *u = o->t[s];
        if (set < 0) continue;
        v[0] = v[1] = v[2] = v[3] = 0;
        if (t->tci[s] && !t->rhw) {
            float E[3], r2;
            n = 3;
            switch (t->tci[s]) {
            case 1: v[0] = N[0]; v[1] = N[1]; v[2] = N[2]; break;
            case 2: v[0] = cam[0]; v[1] = cam[1]; v[2] = cam[2]; break;
            default:                             /* the view vector reflected at the normal */
                E[0] = cam[0]; E[1] = cam[1]; E[2] = cam[2]; if (RS(D3DRS_LOCALVIEWER)) norm3(E); else { E[0] = E[1] = 0; E[2] = 1; }
                r2 = 2 * dot3(E, N); v[0] = E[0] - r2 * N[0]; v[1] = E[1] - r2 * N[1]; v[2] = E[2] - r2 * N[2];
                if (t->tci[s] == 4) { float m = 2.0f * (float)sqrt(v[0] * v[0] + v[1] * v[1] + (v[2] - 1) * (v[2] - 1)); if (m > 0) { v[0] = v[0] / m + 0.5f; v[1] = -v[1] / m + 0.5f; } v[2] = 0; }
            }
        } else if (t->tc[set].p) {
            get(t->tc[set].p + t->tc[set].st * i, t->tc[set].ty, v);
            n = t->tc[set].ty < 4 ? t->tc[set].ty + 1 : t->tc[set].ty == 7 || t->tc[set].ty == 10 || t->tc[set].ty == 12 || t->tc[set].ty == 16 ? 4 : 2;
        }
        if (cnt && !t->rhw) {
            float w[4]; if (n < 4) v[n] = 1;     /* (u, v) has its 1 in the third place: the translation is in _31, _32 */
            for (k = n + 1; k < 4; k++) v[k] = 0;
            xf4(&d->s.xf[RXXF_TEX + s], v[0], v[1], v[2], v[3], w); memcpy(v, w, sizeof v); n = cnt;
        }
        if (d->r.vproj[s]) v[2] = v[RX_MAX(n, 2) - 1];
        u[0] = v[0]; u[1] = v[1]; u[2] = v[2]; u[3] = v[3];
    }
}

/* ---- clipping and the viewport -------------------------------------------------- */
static void view(const RXDEV *d, RXV *v)
{
    const D3DVIEWPORT9 *p = &d->s.vp; float w = v->q != 0 ? 1.0f / v->q : 1.0f;
    v->x = (float)p->X + (1.0f + v->x * w) * (float)p->Width * 0.5f; v->y = (float)p->Y + (1.0f - v->y * w) * (float)p->Height * 0.5f;
    v->z = p->MinZ + v->z * w * (p->MaxZ - p->MinZ); v->q = w;
    rx_fix_xy(v);
}
/* Which planes is it outside of?  Numbers above 0 can be compared by their
 * bits, and a comparison of floats is dear on a slow FPU. */
static DWORD outcode(const TNL *t, const RXV *v)
{
    float w = v->q; DWORD c = 0; int i; const int *b = (const int *)&v->x; const int q = b[3], x = b[0] & 0x7FFFFFFF, y = b[1] & 0x7FFFFFFF, z = b[2];
    if (q < 0x358637BD) {                        /* w below 0.000001 */
        c = 4; if (v->x < -w) c |= 0x10000UL; if (v->x > w) c |= 0x20000UL; if (v->y < -w) c |= 0x40000UL; if (v->y > w) c |= 0x80000UL;
        if (v->z < 0) c |= 1; if (v->z > w) c |= 2;
    } else {
        if (x > q) c |= b[0] < 0 ? 0x10000UL : 0x20000UL; if (y > q) c |= b[1] < 0 ? 0x40000UL : 0x80000UL;
        if (z < 0) { if (z & 0x7FFFFFFF) c |= 1; } else if (z > q) c |= 2;
    }
    if (c) { if (v->x < -w * t->gx) c |= 8; if (v->x > w * t->gx) c |= 16; if (v->y < -w * t->gy) c |= 32; if (v->y > w * t->gy) c |= 64; }
    for (i = 0; i < t->nplane; i++) if (v->x * t->plane[i][0] + v->y * t->plane[i][1] + v->z * t->plane[i][2] + w * t->plane[i][3] < 0) c |= 128UL << i;
    return c;
}
static float pdist(const TNL *t, int k, const RXV *v)
{
    switch (k) {
    case 0: return v->z; case 1: return v->q - v->z; case 2: return v->q - 1e-6f;
    case 3: return v->x + v->q * t->gx; case 4: return v->q * t->gx - v->x; case 5: return v->y + v->q * t->gy; case 6: return v->q * t->gy - v->y;
    default: k -= 7; return v->x * t->plane[k][0] + v->y * t->plane[k][1] + v->z * t->plane[k][2] + v->q * t->plane[k][3];
    }
}
static void lerpv(RXV *o, const RXV *a, const RXV *b, float f)
{
    const float *p = (const float *)a, *q = (const float *)b; float *w = (float *)o; int i, n = (int)(offsetof(RXV, dc) / sizeof(float));
    for (i = 0; i < n; i++) w[i] = p[i] + (q[i] - p[i]) * f;
    o->dc = a->dc == b->dc ? a->dc : pack(o->d); o->sc = a->sc == b->sc ? a->sc : (DWORD)rx_f2i(o->s[0]) | ((DWORD)rx_f2i(o->s[1]) << 8) | ((DWORD)rx_f2i(o->s[2]) << 16);
}
/* a triangle in clip space; some of its corners are outside of the planes in code */
static void clipped(RXDEV *d, const TNL *t, const RXV *a, const RXV *b, const RXV *c, DWORD code)
{
    RXV p[2][20]; int n = 3, k, i, cur = 0; DWORD dc = a->dc, sc = a->sc;
    p[0][0] = *a; p[0][1] = *b; p[0][2] = *c;
    for (k = 0; k < 7 + t->nplane; k++) if (code & (1UL << k)) {
        RXV *s = p[cur], *o = p[cur ^ 1]; int m = 0; float d0 = pdist(t, k, &s[0]), da = d0;
        for (i = 0; i < n; i++) {
            float db = i + 1 < n ? pdist(t, k, &s[i + 1]) : d0; const RXV *q = &s[i + 1 < n ? i + 1 : 0];
            if (da >= 0) o[m++] = s[i];
            if ((da >= 0) != (db >= 0)) lerpv(&o[m++], &s[i], q, da / (da - db));
            da = db;
        }
        n = m; cur ^= 1;
        if (n < 3) return;
    }
    for (i = 0; i < n; i++) { p[cur][i].clip = 0; view(d, &p[cur][i]); if (p[cur][i].clip) return; if (d->r.solid) rx_fix_attr(&d->r, &p[cur][i]); if (d->r.flat) { p[cur][i].dc = dc; p[cur][i].sc = sc; } }
    for (i = 1; i + 1 < n; i++) rx_tri(&d->r, &p[cur][0], &p[cur][i], &p[cur][i + 1]);
}

/* a vertex shader 3.0 over the whole range, 64 at a time */
static void shade(RXDEV *d, TNL *t, RXV *V, float *psz, UINT first, UINT nv, float size)
{
    UINT i, n; int k, c, j; float v[4];
    t->first = first; t->vc = V; t->vp = psz;
    for (i = 0; i < nv; i += n) {
        n = nv - i < 64 ? nv - i : 64;
        for (k = 0; k < t->nin; k++) for (j = 0; j < (int)n; j++) { get(t->in[k].e.p + t->in[k].e.st * (first + i + j), t->in[k].e.ty, v); for (c = 0; c < 4; c++) t->in[k].to[c * 64 + j] = v[c]; }
        for (j = 0; j < (int)n; j++) psz[i + j] = size;
        rx_sm_vrun(((RXSH *)d->s.vs)->sm, V + i, psz + i, (int)n, !d->r.sm && !d->r.easy);
    }
    if (d->r.easy == 2 && !rx_sm_corners(V, nv)) { d->hard = 1; rx_prepare(d); d->hard = 0; d->dirty = 1; }           /* (dxsm.c: this call needs the shader itself) */
}

UINT rx_prim_verts(int prim, UINT n)
{
    switch (prim) { case 1: return n; case 2: return n * 2; case 3: return n + 1; case 4: return n * 3; case 5: case 6: return n + 2; default: return 0; }
}
/* vertex i of the call, when the first triangle asks for it: its place */
static void one(RXDEV *d, const TNL *t, RXV *V, float *psz, BYTE *done, UINT i, UINT first, float size, int prim)
{
    RXV *v = &V[i];
    done[i] = 1; psz[i] = size; vertex(d, t, first + i, v, &psz[i], 1);
    if (t->rhw) {
        v->clip = 0;
        if (v->x < -8000.0f) v->clip |= 0x10008UL; else if (v->x > 8000.0f) v->clip |= 0x20010UL;
        if (v->y < -8000.0f) v->clip |= 0x40020UL; else if (v->y > 8000.0f) v->clip |= 0x80040UL;
        if (!(v->x == v->x) || !(v->y == v->y)) v->clip = 0xFFFFFFFFUL;
        if (!v->clip) rx_fix_xy(v);
        return;
    }
    v->clip = outcode(t, v);
    if (v->clip & 0xFFFF) return;
    {
        float w = v->q;
        view(d, v);
        if (prim == 1 && RS(D3DRS_POINTSCALEENABLE)) {
            float q = asf(RS(D3DRS_POINTSCALE_A)) + asf(RS(D3DRS_POINTSCALE_B)) * w + asf(RS(D3DRS_POINTSCALE_C)) * w * w;
            if (q > 0) psz[i] *= (float)d->s.vp.Height * (float)sqrt(1.0f / q);
        }
    }
}
/* and what it looks like, when a triangle is really drawn */
static void looks(RXDEV *d, const TNL *t, RXV *v, BYTE *done, UINT i, UINT first)
{
    float s; done[i] = 3; vertex(d, t, first + i, v, &s, 2);
    if (d->r.solid) rx_fix_attr(&d->r, v);
}
static UINT ix(const void *idx, int isz, UINT i) { return !idx ? i : isz == 2 ? ((const WORD *)idx)[i] : ((const DWORD *)idx)[i]; }
/* triangle i (corners a, b, c) and the next one as one rectangle */
static int same(const RXRS *r, const RXV *a, const RXV *b)
{
    int k; if (a == b) return 1;
    if (a->x != b->x || a->y != b->y || a->dc != b->dc || a->sc != b->sc) return 0;
    for (k = 0; k < r->na; k++) if (((const float *)a)[r->al[k]] != ((const float *)b)[r->al[k]]) return 0;
    return 1;
}
static int quad(RXDEV *d, const TNL *t, int prim, UINT i, RXRS *r, RXV *V, float *psz, BYTE *done, const void *idx, int isz, int basev, UINT minv, UINT nv, float size, UINT a, UINT b, UINT c)
{
    const RXV *v[3], *n[3]; UINT e[3]; int k, j, m[3], free1 = -1, free2 = -1;
    i++;
    if (prim == 4) { e[0] = ix(idx, isz, i * 3) - minv; e[1] = ix(idx, isz, i * 3 + 1) - minv; e[2] = ix(idx, isz, i * 3 + 2) - minv; }
    else if (prim == 5) { e[0] = ix(idx, isz, i) - minv; e[1] = ix(idx, isz, i + 1 + (i & 1)) - minv; e[2] = ix(idx, isz, i + 2 - (i & 1)) - minv; }
    else { e[0] = ix(idx, isz, i + 1) - minv; e[1] = ix(idx, isz, i + 2) - minv; e[2] = ix(idx, isz, 0) - minv; }
    v[0] = &V[a]; v[1] = &V[b]; v[2] = &V[c];
    if (r->solid || (v[0]->X != v[1]->X && v[0]->Y != v[1]->Y && v[0]->X != v[2]->X && v[0]->Y != v[2]->Y)) return 0;       /* (not upright) */
    for (k = 0; k < 3; k++) { if (e[k] >= nv) return 0; if (!done[e[k]]) one(d, t, V, psz, done, e[k], minv + basev, size, prim); n[k] = &V[e[k]]; if (n[k]->clip & 0xFFFF) return 0; if (done[e[k]] == 1) looks(d, t, &V[e[k]], done, e[k], minv + basev); m[k] = 0; }
    for (k = 0; k < 3; k++) {
        for (j = 0; j < 3; j++) if (!m[j] && same(r, v[k], n[j])) { m[j] = 1; break; }
        if (j == 3) { if (free1 >= 0) return 0; free1 = k; }
    }
    if (free1 < 0) return 0;
    for (j = 0; j < 3; j++) if (!m[j]) free2 = j;
    {   /* both must be seen from the same side */
        float d1 = (v[1]->x - v[0]->x) * (v[2]->y - v[0]->y) - (v[2]->x - v[0]->x) * (v[1]->y - v[0]->y), d2 = (n[1]->x - n[0]->x) * (n[2]->y - n[0]->y) - (n[2]->x - n[0]->x) * (n[1]->y - n[0]->y);
        if ((d1 < 0) != (d2 < 0)) return 0;
    }
    return rx_rect(r, v[free1], v[(free1 + 1) % 3], v[(free1 + 2) % 3], n[free2]);
}

HRESULT rx_draw(RXDEV *d, int prim, UINT count, const RXSRC *src, const void *idx, int isz, int basev, UINT minv, UINT nv)
{
    static TNL g_t; TNL *t = &g_t; RXV *V; float *psz; BYTE *done; UINT i, need; float size = asf(RS(D3DRS_POINTSIZE)); int e;
    if (!count) return D3D_OK;
    setup(d, src, t);
    if (!t->pos.p && !t->vs) return D3DERR_INVALIDCALL;
    if (idx) {                                   /* the range that is really used, not the one the program names */
        UINT n = rx_prim_verts(prim, count), lo = 0xFFFFFFFFUL, hi = 0, v;
        for (i = 0; i < n; i++) { v = isz == 2 ? ((const WORD *)idx)[i] : ((const DWORD *)idx)[i]; if (v < lo) lo = v; if (v > hi) hi = v; }
        if (lo > hi || (long)lo + basev < 0) return D3DERR_INVALIDCALL;
        minv = lo; nv = hi - lo + 1;
    }
    /* never past the end of a buffer, whatever the program says */
    for (e = 0; e < d->s.decl->n; e++) {
        const D3DVERTEXELEMENT9 *q = &d->s.decl->e[e]; UINT st, left, end = q->Offset + g_esz[q->Type < 17 ? q->Type : 17], have;
        if (q->Stream >= 16 || !src->p[q->Stream]) continue;
        st = src->stride[q->Stream]; left = src->left[q->Stream];
        if (left == 0xFFFFFFFFUL) continue;
        have = left < end ? 0 : st ? (left - end) / st + 1 : 0xFFFFFF;
        if (minv + basev >= have) return D3DERR_INVALIDCALL;
        if (nv > have - minv - basev) nv = have - minv - basev;
    }
    need = nv * (t->sm ? 2 * sizeof(RXV) + 9 : sizeof(RXV) + 5);
    if (d->vbufn < need) { rx_free(d->vbuf); d->vbuf = (BYTE *)rx_alloc(need + 1024); d->vbufn = d->vbuf ? need + 1024 : 0; if (!d->vbuf) return E_OUTOFMEMORY; }
    V = (RXV *)d->vbuf; psz = (float *)(V + nv); done = (BYTE *)(psz + nv); memset(done, 0, nv);
    if (t->sm) { V = (RXV *)d->vbuf; psz = (float *)(V + 2 * nv); done = (BYTE *)(psz + 2 * nv); memset(done, 0, nv); shade(d, t, V + nv, psz + nv, minv + basev, nv, size); }
#define NEED(i) if (!done[i]) one(d, t, V, psz, done, (i), minv + basev, size, prim)
#define LOOKS(i) if (done[i] == 1) looks(d, t, &V[i], done, (i), minv + basev)
#define VX(k) (ix(idx, isz, (k)) - minv)
    if (!t->sm && d->r.easy == 2) {              /* a pixel shader the texture stages do: all corners first, to see whether that is right (dxsm.c) */
        for (i = 0; i < nv; i++) { NEED(i); LOOKS(i); }
        if (!rx_sm_corners(V, nv)) { d->hard = 1; rx_prepare(d); d->hard = 0; d->dirty = 1; }
        else if (d->r.solid) for (i = 0; i < nv; i++) rx_fix_attr(&d->r, &V[i]);
    }
    for (i = 0; i < count; i++) {
        UINT a, b, c; const RXV *p, *q, *w;
        switch (prim) {
        case 1: a = VX(i); if (a >= nv) continue; NEED(a); if (!V[a].clip) LOOKS(a); if (!V[a].clip) { float s = psz[a], mx = asf(RS(D3DRS_POINTSIZE_MAX)), mn = asf(RS(D3DRS_POINTSIZE_MIN)); if (s > mx) s = mx; if (s < mn) s = mn; rx_point(&d->r, &V[a], s > 64 ? 64.0f : s); } continue;
        case 2: case 3:
            a = VX(prim == 2 ? i * 2 : i); b = VX(prim == 2 ? i * 2 + 1 : i + 1);
            if (a >= nv || b >= nv) continue;
            NEED(a); NEED(b);
            if (V[a].clip & V[b].clip) continue;
            LOOKS(a); LOOKS(b);
            if (!((V[a].clip | V[b].clip) & 0xFFFF)) rx_line(&d->r, &V[a], &V[b]);
            else if (!t->rhw) {                  /* cut the line at each plane */
                RXV s = V[a], f = V[b]; int k, out = 0; if (!(s.clip & 0xFFFF)) { vertex(d, t, (UINT)((long)(minv + a) + basev), &s, &size, 3); if (!t->sm && d->r.easy == 2) rx_sm_corners(&s, 1); } if (!(f.clip & 0xFFFF)) { vertex(d, t, (UINT)((long)(minv + b) + basev), &f, &size, 3); if (!t->sm && d->r.easy == 2) rx_sm_corners(&f, 1); }
                for (k = 0; k < 7 + t->nplane && !out; k++) { float da = pdist(t, k, &s), db = pdist(t, k, &f); RXV m; if (da < 0 && db < 0) out = 1; else if (da < 0) { lerpv(&m, &s, &f, da / (da - db)); s = m; } else if (db < 0) { lerpv(&m, &s, &f, da / (da - db)); f = m; } }
                if (!out) { view(d, &s); view(d, &f); rx_line(&d->r, &s, &f); }
            }
            continue;
        case 4: a = VX(i * 3); b = VX(i * 3 + 1); c = VX(i * 3 + 2); break;
        case 5: a = VX(i); b = VX(i + 1 + (i & 1)); c = VX(i + 2 - (i & 1)); break;
        case 6: a = VX(i + 1); b = VX(i + 2); c = VX(0); break;
        default: return D3DERR_INVALIDCALL;
        }
        if (a >= nv || b >= nv || c >= nv || a == b || b == c || a == c) continue;        /* (strips are sewn together with triangles of no area) */
        NEED(a); NEED(b); NEED(c);
        p = &V[a]; q = &V[b]; w = &V[c];
        if (p->clip & q->clip & w->clip) continue;                     /* all outside of the same plane */
        if (!((p->clip | q->clip | w->clip) & 0xFFFF)) {
            if (d->r.cull > 1) { __int64 s = cros(q->X - p->X, w->Y - p->Y, w->X - p->X, q->Y - p->Y); if (d->r.cull == 2 ? s >= 0 : s <= 0) continue; }        /* seen from behind */
            LOOKS(a); LOOKS(b); LOOKS(c);
            if (i + 1 < count && prim >= 4 && quad(d, t, prim, i, &d->r, V, psz, done, idx, isz, basev, minv, nv, size, a, b, c)) { i++; continue; }
            rx_tri(&d->r, p, q, w); continue;
        }
        {
            /* corners that need no clipping were already put into the viewport: from the start again */
            RXV s[3]; const RXV *o[3]; UINT v[3]; int k; float dummy; DWORD code = (p->clip | q->clip | w->clip) & 0xFFFF;
            o[0] = p; o[1] = q; o[2] = w; v[0] = a; v[1] = b; v[2] = c; LOOKS(a); LOOKS(b); LOOKS(c);
            for (k = 0; k < 3; k++) if (o[k]->clip & 0xFFFF && !t->rhw) s[k] = *o[k]; else vertex(d, t, (UINT)((long)(minv + v[k]) + basev), &s[k], &dummy, 3);
            if (!t->sm && d->r.easy == 2) for (k = 0; k < 3; k++) if (!(o[k]->clip & 0xFFFF && !t->rhw)) rx_sm_corners(&s[k], 1);
            if (t->rhw) {                        /* far outside of the screen: back to clip space */
                const D3DVIEWPORT9 *vp = &d->s.vp;
                for (k = 0; k < 3; k++) { float W = s[k].q != 0 ? 1.0f / s[k].q : 1.0f, X = s[k].x, Y = s[k].y; if (!(X == X) || !(Y == Y)) break; s[k].x = ((X - vp->X) / (vp->Width * 0.5f) - 1) * W; s[k].y = (1 - (Y - vp->Y) / (vp->Height * 0.5f)) * W; s[k].z *= W; s[k].q = W; }
                if (k < 3) continue;
                { float mn = vp->MinZ, mx = vp->MaxZ; d->s.vp.MinZ = 0; d->s.vp.MaxZ = 1; clipped(d, t, &s[0], &s[1], &s[2], 0x7F); d->s.vp.MinZ = mn; d->s.vp.MaxZ = mx; }
                continue;
            }
            clipped(d, t, &s[0], &s[1], &s[2], code);
        }
    }
    return D3D_OK;
}
