/*
 * dxsm.c - RetroExtender DirectX: shaders of version 2 and 3
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A pixel shader from version 2.0 on, or a vertex shader 3.0, becomes a list
 * for sm/smcore.c, which counts 64 pixels or vertices at a time in floating
 * point (with SSE2 where the system allows it).  Here is the rest: taking the
 * program apart, constants and textures before a drawing call, the squares of
 * 2 x 2 pixels a triangle covers, depth, stencil, blending, several targets.
 */
#include "dxsh.h"
#include "dxfix.h"
#include "sm/smcore.h"

typedef struct RXSM {
    SMP p; SMI *ins; int vs, ver, nin, nout, ndef, nc, relc, colours; DWORD samps, pos; BYTE kind[20];         /* samps: samplers that are read; pos: 1 vPos, 2 vFace */
    struct { BYTE reg, usage, index, mask; } in[16], out[16];
    WORD c[256]; struct { int c; float v[4]; } *def; int idef[16][4]; int bdef[16]; WORD hasi, hasb;           /* c: the constant in each place from SMR_C on */
    int easy, ntx; struct { BYTE samp, in, u, v, carg, aarg; } tx[4]; struct { BYTE in, c, nk, zero, k[4], kc[4]; } ch[4];          /* a shader that only multiplies, see easy() */
} RXSM;
typedef struct { SMROW (*r)[4]; float last[256][4]; const RXSM *of; float c[256][4]; int ic[16][4], bc[16]; SMTEX *tex; int kill[SMN + 4]; SMCTX x; } SMSIDE;      /* registers and constants of one kind of shader */
static const SMFN *g_f; static SMSIDE *g_side[2];
static int sse2_ok(void)                         /* the processor has SSE2, and the system keeps its registers (WINSIMD does on NT 3.x) */
{
    static int n = -1; char b[4];
    if (n >= 0) return n;
    if (GetEnvironmentVariableA("REX_NOSSE2", b, sizeof b)) return n = 0;
    return n = rx_has_sse2();
}
static void wide(DWORD fmt, BYTE *p, DWORD *argb, int n, int write); static void triangle(RXRS *r, const RXV *a, const RXV *b, const RXV *c); static void onedot(RXRS *r, const RXV *v, int x, int y);
static int ready(void)
{
    int i;
    if (!g_f) { g_f = sse2_ok() ? sse_sm() : x87_sm(); if (!g_f) g_f = x87_sm(); if (rx_tracing) rx_log("shaders 2.0 and 3.0: counted with %s", g_f == x87_sm() ? "the FPU" : "SSE2"); }
    for (i = 0; i < 2; i++) if (!g_side[i]) {
        BYTE *p = (BYTE *)rx_alloc((SMR_C + 256) * 4 * sizeof(SMROW) + 16); SMSIDE *s = (SMSIDE *)rx_alloc(sizeof *s); if (!p || !s) return 0;
        s->tex = (SMTEX *)rx_alloc(20 * sizeof(SMTEX)); if (!s->tex) return 0;
        s->r = (SMROW (*)[4])(((DWORD)p + 15) & ~15UL); g_side[i] = s;
    }
    rx_tri_sm = triangle; rx_dot_sm = onedot; rx_wide = wide;
    return 1;
}

/* rows of formats with more than 8 bits a channel, for everybody else */
static void wide(DWORD fmt, BYTE *p, DWORD *argb, int n, int write)
{
    static BYTE raw[4 * sizeof(SMROW) + 16]; SMROW *q = (SMROW *)(((DWORD)raw + 15) & ~15UL); const int f = rx_sm_format(fmt), sz = rx_fmt(fmt)->bits / 8; BYTE *at[SMN]; int m[SMN], i, k;
    for (; n > 0; n -= SMN, argb += SMN, p += SMN * sz) {
        k = n < SMN ? n : SMN; for (i = 0; i < SMN; i++) { at[i] = i < k ? p + i * sz : NULL; m[i] = i < k ? -1 : 0; }
        if (write) { for (i = 0; i < k; i++) { q[0][i] = (float)(argb[i] >> 16 & 255) / 255.0f; q[1][i] = (float)(argb[i] >> 8 & 255) / 255.0f; q[2][i] = (float)(argb[i] & 255) / 255.0f; q[3][i] = (float)(argb[i] >> 24) / 255.0f; } g_f->store(f, (void *)at, q, m, k); }
        else { DWORD o[SMN]; g_f->fetch(f, (void *)at, q, SMN); g_f->pack(q, o, SMN, 0); memcpy(argb, o, k * 4); }
    }
}

/* ---- a program from its tokens ------------------------------------------------------------ */
static int place(RXSM *p, int c) { int i; for (i = 0; i < p->nc; i++) if (p->c[i] == c) return SMR_C + i; if (p->nc >= 256) return SMR_ZERO; p->c[p->nc] = (WORD)c; return SMR_C + p->nc++; }
static int where(RXSM *p, const SHREG *r)
{
    switch (r->type) {
    case SR_TEMP: return SMR_TEMP + (r->num & 31); case SR_INPUT: return SMR_IN + (r->num & 15); case SR_CONST: return place(p, r->num);
    case SR_ADDR: return p->vs ? SMR_ADDR : SMR_IN + 2 + (r->num & 7);
    case SR_RAST: return SMR_OUT + (r->num < 3 ? r->num : 0); case SR_ATTR: return SMR_OUT + 3 + (r->num & 1); case SR_TEXOUT: return p->ver >= 0x300 ? SMR_OUT + (r->num & 15) : SMR_OUT + 5 + (r->num & 7);
    case SR_COLOROUT: return SMR_OUT + (r->num & 3); case SR_DEPTHOUT: return SMR_DEPTH; case SR_PRED: return SMR_PRED;
    case SR_MISC: p->pos |= r->num ? 2 : 1; return r->num ? SMR_FACE : SMR_POS;
    default: return SMR_ZERO;
    }
}
static void source(RXSM *p, SMSRC *s, const SHREG *r, int row)
{
    SHREG q = *r; q.num = (WORD)(q.num + row); memcpy(s->sw, r->sw, 4); s->neg = r->mod == 1 || r->mod == 12; s->abs = r->mod == 11 || r->mod == 12; s->num = q.num; s->rel = r->rel ? r->reltype == SR_LOOP ? 2 : 1 : 0; s->relsw = r->relsw;
    if (s->rel && r->type == SR_CONST) { s->reg = SMR_C; p->relc = 1; } else s->reg = (unsigned short)where(p, &q);
}
/* component by component, each from the same component: the result may go straight into a source */
static int plain(int op) { switch (op) { case SH_MOV: case SH_ADD: case SH_SUB: case SH_MUL: case SH_MAD: case SH_MIN: case SH_MAX: case SH_SLT: case SH_SGE: case SH_LRP: case SH_CMP: case SH_CND: case SH_FRC: case SH_ABS: case SH_SGN: return 1; } return 0; }
static void owns(SMI *I)
{
    int k, c; I->own = 0;
    for (k = 0; k < I->ns; k++) if (I->s[k].reg == I->d) { if (!plain(I->op)) { I->own = 1; return; } for (c = 0; c < 4; c++) if (I->mask >> c & 1 && I->s[k].sw[c] != c) { I->own = 1; return; } }
}
/* Many pixel shaders do no more than texture x colour of the corners x
 * constant.  dxras.c does that in whole numbers, several times as fast as
 * registers of 64 floating-point numbers (measured: 40 sprites of ANGLE's on
 * NT 3.1, see rx_sm_easy).  Each component of each register is followed as a
 * product: textures, inputs, constants.  At the end: every channel of the
 * result has at most one input, and each texture is taken as it is (r to r,
 * g to g, b to b, a to a) or by its alpha. */
typedef struct { signed char n; BYTE kind[6], num[6], c[6]; } PROD;     /* n: factors; -1 something else, -2 zero.  kind: 0 texture, 1 input, 2 constant */
static const PROD g_odd = { -1 }, g_none = { -2 };
static PROD times(const PROD *a, const PROD *b)
{
    PROD o; int i;
    if (a->n == -1 || b->n == -1) return g_odd;
    if (a->n == -2 || b->n == -2) return g_none;
    if (a->n + b->n > 6) return g_odd;
    o = *a; for (i = 0; i < b->n; i++) { o.kind[o.n] = b->kind[i]; o.num[o.n] = b->num[i]; o.c[o.n++] = b->c[i]; }
    return o;
}
static PROD value(const RXSM *p, PROD (*r)[4], const SMSRC *s, int c)
{
    PROD o; int k; memset(&o, 0, sizeof o); c = s->sw[c] & 3;
    if (s->neg || s->abs || s->rel) return g_odd;
    if (s->reg < 32) return r[s->reg][c];
    o.n = 1; o.c[0] = (BYTE)c;
    if (s->reg >= SMR_IN && s->reg < SMR_IN + 16) { o.kind[0] = 1; o.num[0] = (BYTE)(s->reg - SMR_IN); return o; }
    if (s->reg < SMR_C || s->reg - SMR_C >= p->nc) return g_odd;
    for (k = p->ndef - 1; k >= 0; k--) if (p->def[k].c == p->c[s->reg - SMR_C]) { const float v = p->def[k].v[c]; if (v == 0) return g_none; if (v == 1.0f) { o.n = 0; return o; } break; }
    o.kind[0] = 2; o.num[0] = (BYTE)(s->reg - SMR_C); return o;
}
static void easy(RXSM *p)
{
    PROD (*r)[4], n[4], a, b, *o; int i, k, c, t, seen[4][4];
    if (p->vs || p->p.flow || p->p.kills || p->p.depth || p->pos || p->relc || p->colours != 1 || p->p.n > 24 || (r = (PROD (*)[4])rx_alloc(33 * sizeof *r)) == NULL) return;
    for (i = 0; i < 33; i++) for (c = 0; c < 4; c++) r[i][c] = g_odd;
    o = r[32];
    for (i = 0; i < p->p.n; i++) {
        const SMI *I = &p->ins[i]; PROD *d = I->d < 32 ? r[I->d] : I->d == SMR_OUT ? o : NULL;
        if (!d || I->pred || I->drel) goto no;
        if (I->op == SH_TEX) {
            a = value(p, r, &I->s[0], 0); b = value(p, r, &I->s[0], 1);
            if (I->spec || a.n != 1 || b.n != 1 || a.kind[0] != 1 || b.kind[0] != 1 || a.num[0] != b.num[0] || I->samp >= 16 || p->kind[I->samp] != 1) goto no;
            for (t = 0; t < p->ntx; t++) if (p->tx[t].samp == I->samp && p->tx[t].in == a.num[0] && p->tx[t].u == a.c[0] && p->tx[t].v == b.c[0]) break;
            if (t == p->ntx) { if (t == 4) goto no; p->tx[t].samp = I->samp; p->tx[t].in = a.num[0]; p->tx[t].u = a.c[0]; p->tx[t].v = b.c[0]; p->ntx++; }
            for (c = 0; c < 4; c++) if (I->mask >> c & 1) { memset(&d[c], 0, sizeof d[c]); d[c].n = 1; d[c].num[0] = (BYTE)t; d[c].c[0] = (BYTE)(I->s[1].sw[c] & 3); }
            continue;
        }
        for (c = 0; c < 4; c++) if (I->mask >> c & 1) {
            n[c] = g_odd;
            switch (I->op) {
            case SH_MOV: n[c] = value(p, r, &I->s[0], c); break;
            case SH_MUL: a = value(p, r, &I->s[0], c); b = value(p, r, &I->s[1], c); n[c] = times(&a, &b); break;
            case SH_ADD: a = value(p, r, &I->s[0], c); b = value(p, r, &I->s[1], c); if (a.n == -2) n[c] = b; else if (b.n == -2) n[c] = a; break;
            case SH_MAD: a = value(p, r, &I->s[0], c); b = value(p, r, &I->s[1], c); a = times(&a, &b); b = value(p, r, &I->s[2], c); if (a.n == -2) n[c] = b; else if (b.n == -2) n[c] = a; break;
            default: break;
            }
        }
        for (c = 0; c < 4; c++) if (I->mask >> c & 1) { if (I->sat) for (k = 0; k < n[c].n; k++) if (n[c].kind[k] == 2) n[c].n = -1; d[c] = n[c]; }          /* (cut at 1 on the way: only right without a constant beyond 1) */
    }
    memset(seen, 0, sizeof seen); memset(p->ch, 0, sizeof p->ch);
    for (c = 0; c < 4; c++) {
        p->ch[c].in = 255; if (o[c].n == -1) goto no;
        if (o[c].n == -2) { p->ch[c].zero = 1; continue; }
        for (k = 0; k < o[c].n; k++) switch (o[c].kind[k]) {
        case 0: t = o[c].num[k]; if (seen[t][c] || (o[c].c[k] != c && o[c].c[k] != 3)) goto no; seen[t][c] = o[c].c[k] == 3 ? 2 : 1; break;
        case 1: if (p->ch[c].in != 255) goto no; p->ch[c].in = o[c].num[k]; p->ch[c].c = o[c].c[k]; break;
        default: if (p->ch[c].nk == 4) goto no; p->ch[c].k[p->ch[c].nk] = o[c].num[k]; p->ch[c].kc[p->ch[c].nk++] = o[c].c[k]; break;
        }
    }
    for (t = 0; t < p->ntx; t++) {               /* red, green and blue all with the texture's own, or all with its alpha, or all without it; (a channel that is zero anyway follows the others) */
        int w = -1; for (c = 0; c < 3; c++) if (!p->ch[c].zero) { if (w >= 0 && seen[t][c] != w) goto no; w = seen[t][c]; }
        p->tx[t].carg = (BYTE)(w < 0 ? 0 : w); p->tx[t].aarg = (BYTE)(seen[t][3] != 0);
    }
    p->easy = 1;
no: rx_free(r);
}
void rx_sm_free(void *q) { RXSM *p = (RXSM *)q; int i; if (!p) return; for (i = 0; i < 2; i++) if (g_side[i] && g_side[i]->of == p) g_side[i]->of = NULL; rx_free(p->ins); rx_free(p->def); rx_free(p); }
static char *reg_text(const RXSM *p, char *b, int r)         /* t0, v0, c5, oC0 ... */
{
    if (r < 32) wsprintfA(b, "r%d", r); else if (r < SMR_IN + 2 && p->ver < 0x300) wsprintfA(b, "v%d", r - SMR_IN); else if (r < SMR_IN + 16) wsprintfA(b, p->ver < 0x300 ? "t%d" : "v%d", p->ver < 0x300 ? r - SMR_IN - 2 : r - SMR_IN);
    else if (r < SMR_DEPTH) wsprintfA(b, "oC%d", r - SMR_OUT); else if (r >= SMR_C && r - SMR_C < p->nc) wsprintfA(b, "c%d", (int)p->c[r - SMR_C]); else wsprintfA(b, "#%d", r);
    return b + lstrlenA(b);
}
static void listing(const RXSM *p, DWORD ver)                /* into the trace: why a shader is not a simple one */
{
    int i, k, c; char b[200], *q; static const char X[] = "xyzw";
    for (k = 0; k < p->ndef; k++) { const float *f = p->def[k].v; rx_log("   c%d = %d %d %d %d / 1000", (int)p->def[k].c, (int)(f[0] * 1000), (int)(f[1] * 1000), (int)(f[2] * 1000), (int)(f[3] * 1000)); }
    for (i = 0; i < p->p.n && i < 40; i++) {
        const SMI *I = &p->ins[i]; const char *n = rx_sh_name(ver, I->op); q = b; wsprintfA(q, "%s%s ", (LPSTR)(n ? n : "?"), (LPSTR)(I->sat ? "_sat" : "")); q += lstrlenA(q); q = reg_text(p, q, I->d); *q++ = '.'; for (c = 0; c < 4; c++) if (I->mask >> c & 1) *q++ = X[c];
        for (k = 0; k < I->ns && k < 4; k++) { *q++ = ','; *q++ = ' '; if (I->op == SH_TEX && k == 1) { wsprintfA(q, "s%d", (int)I->samp); q += lstrlenA(q); } else { if (I->s[k].neg) *q++ = '-'; if (I->s[k].abs) *q++ = '|'; q = reg_text(p, q, I->s[k].reg); } *q++ = '.'; for (c = 0; c < 4; c++) *q++ = X[I->s[k].sw[c] & 3]; }
        *q = 0; rx_log("   %s", (LPSTR)b);
    }
}
void *rx_sm_make(const DWORD *fn, int n)
{
    RXSM *p; int at, l, k, r, no = 0, nl = 0, open[40], loop[8], lab[32]; SHI o; const int v = SH_VER(fn[0]);
    if (!ready() || (p = (RXSM *)rx_alloc(sizeof *p)) == NULL) return NULL;
    p->vs = SH_VS(fn[0]); p->ver = v; p->ins = (SMI *)rx_alloc(((DWORD)n * 2 + 8) * sizeof(SMI)); p->def = rx_alloc((DWORD)n * 4 + 32); if (!p->ins || !p->def) goto no;
    for (k = 0; k < 32; k++) lab[k] = -1;
    for (at = 1; at < n; at += l) {
        SMI *I = &p->ins[p->p.n]; int rows, op;
        l = rx_sh_ins(fn[0], fn + at, n - at, &o); if (!l) goto no;
        op = o.op; if (op == SH_END) break;
        if (op == SH_NOP || op == SH_COMMENT) continue;
        if (op == SH_DCL) {
            k = o.d.num;
            if (o.d.type == SR_SAMPLER) { int t = (int)(o.sem >> 27 & 15); if (k < 20) p->kind[k] = (BYTE)(t == 3 ? 2 : t == 4 ? 3 : 1); }
            else if (o.d.type == SR_MISC) where(p, &o.d);
            else if (p->vs && o.d.type == SR_TEXOUT) { if (p->nout < 16) { p->out[p->nout].reg = (BYTE)(k & 15); p->out[p->nout].usage = (BYTE)(o.sem & 31); p->out[p->nout].index = (BYTE)(o.sem >> 16 & 15); p->out[p->nout++].mask = o.d.mask; } }
            else if (p->nin < 16) {
                if (!p->vs && v < 0x300) { p->in[p->nin].usage = (BYTE)(o.d.type == SR_TEXTURE ? 5 : 10); p->in[p->nin].index = (BYTE)k; p->in[p->nin].reg = (BYTE)(o.d.type == SR_TEXTURE ? 2 + (k & 7) : k & 1); }
                else { p->in[p->nin].usage = (BYTE)(o.sem & 31); p->in[p->nin].index = (BYTE)(o.sem >> 16 & 15); p->in[p->nin].reg = (BYTE)(k & 15); }
                p->in[p->nin++].mask = o.d.mask;
            }
            continue;
        }
        if (op == SH_DEF) { p->def[p->ndef].c = o.d.num; memcpy(p->def[p->ndef++].v, o.def.f, 16); continue; }
        if (op == SH_DEFI) { memcpy(p->idef[o.d.num & 15], o.def.i, 16); p->hasi |= (WORD)(1 << (o.d.num & 15)); continue; }
        if (op == SH_DEFB) { p->bdef[o.d.num & 15] = o.def.i[0] != 0; p->hasb |= (WORD)(1 << (o.d.num & 15)); continue; }
        if (op == SH_EXPP) op = SH_EXP; else if (op == SH_LOGP) op = SH_LOG;                       /* (from version 2 on with full precision, in every component) */
        I->op = (unsigned short)op; I->mask = o.d.mask; I->sat = (BYTE)(o.d.mod & 1); I->spec = (BYTE)(o.spec & 7); I->ns = o.ns > 4 ? 4 : o.ns;
        if (o.nd) { I->d = (unsigned short)where(p, &o.d); if (o.d.rel) I->drel = 1; if (o.d.type == SR_COLOROUT) p->colours |= 1 << (o.d.num & 3); if (o.d.type == SR_DEPTHOUT) p->p.depth = 1; }
        if (o.pred) { I->pred = 1; memcpy(I->prsw, o.p.sw, 4); I->prnot = o.p.mod == 13; }
        if (op == SH_SINCOS || op == SH_SGN) I->ns = 1;
        rows = op == SH_M4X4 || op == SH_M3X4 ? 4 : op == SH_M4X3 || op == SH_M3X3 ? 3 : op == SH_M3X2 ? 2 : 0;
        if (rows) {                              /* a matrix: one product for each row, and all of them at once into the result */
            const SMI all = *I; int m = 0;
            for (r = 0; r < rows; r++) if (all.mask >> r & 1) {
                I = &p->ins[p->p.n++]; memset(I, 0, sizeof *I); I->op = (unsigned short)(op == SH_M4X4 || op == SH_M4X3 ? SH_DP4 : SH_DP3); I->ns = 2; I->mask = (BYTE)(1 << r); I->d = SMR_S0; m |= 1 << r;
                source(p, &I->s[0], &o.s[0], 0); source(p, &I->s[1], &o.s[1], r);
            }
            I = &p->ins[p->p.n++]; *I = all; I->op = SH_MOV; I->ns = 1; I->mask = (BYTE)m; memset(I->s, 0, sizeof I->s); I->s[0].reg = SMR_S0; for (k = 0; k < 4; k++) I->s[0].sw[k] = (BYTE)k;
            continue;
        }
        for (k = 0; k < I->ns; k++) if (o.s[k].type == SR_SAMPLER) { memcpy(I->s[k].sw, o.s[k].sw, 4); I->s[k].reg = SMR_ZERO; I->samp = (BYTE)(o.s[k].num < 20 ? o.s[k].num : 0); p->samps |= 1UL << I->samp; } else if (o.s[k].type != SR_LABEL && o.s[k].type != SR_CONSTB && o.s[k].type != SR_CONSTI && o.s[k].type != SR_LOOP) source(p, &I->s[k], &o.s[k], 0);
#define PREDOF(s) { I->pred = 1; memcpy(I->prsw, (s).sw, 4); I->prnot = (s).mod == 13; }
        switch (op) {
        case SH_TEXKILL: I->spec = v > 0x200; p->p.kills = 1; break;
        case SH_IF: case SH_CALLNZ: { const SHREG *s = &o.s[op == SH_IF ? 0 : 1]; if (s->type == SR_PRED) PREDOF(*s) else { I->prnot = s->mod == 13; I->to = (int)(s->num & 15) << 16; } if (op == SH_CALLNZ) { I->to |= o.s[0].num & 31; break; } }
        case SH_IFC: if (no < 40) open[no++] = p->p.n; break;
        case SH_LOOP: I->spec = (BYTE)(o.s[1].num & 15); if (nl < 8) loop[nl++] = p->p.n; if (no < 40) open[no++] = p->p.n; break;
        case SH_REP: I->spec = (BYTE)(o.s[0].num & 15); if (nl < 8) loop[nl++] = p->p.n; if (no < 40) open[no++] = p->p.n; break;
        case SH_ELSE: if (!no) goto no; p->ins[open[no - 1]].to |= p->p.n; open[no - 1] = p->p.n; break;
        case SH_ENDIF: if (!no) goto no; p->ins[open[--no]].to |= p->p.n; break;
        case SH_ENDLOOP: case SH_ENDREP: { int a, q; if (!no || !nl) goto no; no--; a = loop[--nl]; p->ins[a].to |= p->p.n; for (q = a + 1; q < p->p.n; q++) if ((p->ins[q].op == SH_BREAK || p->ins[q].op == SH_BREAKC || p->ins[q].op == SH_BREAKP) && !p->ins[q].to) p->ins[q].to = p->p.n; break; }
        case SH_CALL: I->to = o.s[0].num & 31; break;
        case SH_LABEL: lab[o.s[0].num & 31] = p->p.n + 1; break;
        case SH_BREAKP: PREDOF(o.s[0]) break;
        default: break;
        }
        if ((op >= SH_CALL && op <= SH_LABEL) || (op >= SH_REP && op <= SH_BREAKC) || op == SH_BREAKP) p->p.flow = 1;
        owns(I); p->p.n++;
    }
    for (k = 0; k < p->p.n; k++) if (p->ins[k].op == SH_CALL || p->ins[k].op == SH_CALLNZ) { r = lab[p->ins[k].to & 31]; p->ins[k].to = (p->ins[k].to & ~0xFFFF) | (r < 0 ? p->p.n : r); }
    for (k = 0; k < p->ndef; k++) place(p, p->def[k].c);
    p->p.i = p->ins; p->p.vs = p->vs; p->p.ver = v;
    easy(p); if (rx_tracing && !p->vs) rx_log("pixel shader %X, %d instructions%s", v, p->p.n, (LPSTR)(p->easy ? ", all of them multiplications" : ""));
    if (rx_tracing && !p->vs && !p->easy) listing(p, fn[0]);
    return p;
no: rx_sm_free(p); return NULL;
}

/* ---- constants and textures, before a drawing call --------------------------------------------- */
static int texkind(DWORD f)                      /* a format as smcore.c names it; -1: by way of A8R8G8B8 */
{
    switch (f) {
    case RXF_R16F: return SMF_R16F; case RXF_G16R16F: return SMF_GR16F; case RXF_A16B16G16R16F: return SMF_ARGB16F; case RXF_R32F: return SMF_R32F; case RXF_G32R32F: return SMF_GR32F; case RXF_A32B32G32R32F: return SMF_ARGB32F;
    case RXF_G16R16: return SMF_GR16; case RXF_A16B16G16R16: return SMF_ARGB16; case RXF_L16: return SMF_L16; case RXF_V8U8: return SMF_V8U8; case RXF_Q8W8V8U8: return SMF_Q8W8V8U8; case RXF_V16U16: return SMF_V16U16;
    }
    return rx_isdepth(f) ? SMF_DEPTH : -1;
}
int rx_sm_format(DWORD f) { return texkind(f); }
int rx_sm_ready(void) { return ready(); }
static float asf(DWORD v) { union { DWORD d; float f; } u; u.d = v; return u.f; }
static void texture(RXDEV *d, SMTEX *o, int s)
{
    RXT *x = d->s.tex[s]; const DWORD *q = d->s.smp[s]; int f, l, k; DWORD c;
    o->kind = 0; if (!x) return;
    k = texkind(x->x.fmt); o->fmt = k < 0 ? SMF_ARGB : k; o->nlev = x->x.nlev; o->noa = 0;
    for (f = 0; f < x->x.nface; f++) for (l = 0; l < x->x.nlev; l++) {
        RXLEV *v = &x->x.lev[f][l]; SMLEV *w = &o->l[f][l]; const int deep = x->x.vol ? RX_MAX(x->x.vol >> l, 1) : 1;
        if (k < 0) { rx_lev_texels(v, x->x.pal); if (!v->argb) return; w->bits = (const BYTE *)v->argb; w->pitch = v->ap * 4; if (v->noa) o->noa = 1; } else { w->bits = v->bits; w->pitch = v->pitch; }
        w->w = v->w; w->h = v->h / deep; w->d = deep; w->slice = w->pitch * w->h;
    }
    o->mag = (int)q[D3DSAMP_MAGFILTER]; o->min = (int)q[D3DSAMP_MINFILTER]; o->mip = q[D3DSAMP_MIPFILTER] > 1 ? 2 : (int)q[D3DSAMP_MIPFILTER]; if (o->mag < 1) o->mag = 1; if (o->min < 1) o->min = 1; if (o->mag > 2) o->mag = 2; if (o->min > 2) o->min = 2;
    o->au = (int)q[D3DSAMP_ADDRESSU]; o->av = (int)q[D3DSAMP_ADDRESSV]; o->aw = (int)q[D3DSAMP_ADDRESSW]; if (x->x.nface == 6) o->au = o->av = 3;
    o->bias = asf(q[D3DSAMP_MIPMAPLODBIAS]); o->maxlev = RX_MAX((int)q[D3DSAMP_MAXMIPLEVEL], x->lod); if (o->maxlev >= o->nlev) o->maxlev = o->nlev - 1; o->srgb = q[D3DSAMP_SRGBTEXTURE] != 0; c = q[D3DSAMP_BORDERCOLOR];
    o->border[0] = (float)(c >> 16 & 255) / 255.0f; o->border[1] = (float)(c >> 8 & 255) / 255.0f; o->border[2] = (float)(c & 255) / 255.0f; o->border[3] = (float)(c >> 24) / 255.0f;
    o->shadow = k == SMF_DEPTH && x->x.fmt != RXF_INTZ && x->x.fmt != RXF_DF24;            /* a depth buffer that is read: the result of a comparison (NVIDIA's way), except for the formats that say they give the depth itself */
    o->kind = x->x.nface == 6 ? 2 : x->x.vol ? 3 : 1;
}
static void begin(RXDEV *d, const RXSM *p)
{
    SMSIDE *g = g_side[p->vs]; int i, k, c; const float (*src)[4] = p->vs ? (const float (*)[4])d->s.vc : (const float (*)[4])d->s.pc; const int top = p->vs ? 256 : 224;
    if (g->of != p) for (i = 0; i < p->nc; i++) g->last[i][0] = 1e33f;
    g->of = p;
    for (i = 0; i < p->nc; i++) {
        const float *v = p->c[i] < top ? src[p->c[i]] : src[0]; const int fresh = g->last[i][0] == 1e33f; for (k = p->ndef - 1; k >= 0; k--) if (p->def[k].c == p->c[i]) { v = p->def[k].v; break; }
        for (c = 0; c < 4; c++) if (fresh || *(const DWORD *)&g->last[i][c] != *(const DWORD *)&v[c]) { g_f->fill(g->r[SMR_C + i][c], v[c], SMN); g->last[i][c] = v[c]; }
    }
    if (p->relc) { memcpy(g->c, src, top * 16); for (k = 0; k < p->ndef; k++) if (p->def[k].c < top) memcpy(g->c[p->def[k].c], p->def[k].v, 16); }
    for (i = 0; i < 16; i++) { const int *v = p->hasi >> i & 1 ? p->idef[i] : p->vs ? d->s.vi[i] : d->s.pi[i]; memcpy(g->ic[i], v, 16); g->bc[i] = p->hasb >> i & 1 ? p->bdef[i] : p->vs ? d->s.vb[i] : d->s.pb[i]; }
    for (i = 0; i < 20; i++) if (p->samps >> i & 1) texture(d, &g->tex[i], p->vs ? 17 + (i & 3) : i);
    g->x.r = g->r; g->x.c = (const float (*)[4])g->c; g->x.nc = top; g->x.ic = (const int (*)[4])g->ic; g->x.bc = g->bc; g->x.tex = g->tex; g->x.kill = (int *)(((DWORD)g->kill + 15) & ~15UL);
}

/* ---- vertices ------------------------------------------------------------------------------------- */
int rx_sm_is(const void *q, int vs) { const RXSM *p = (const RXSM *)q; return p && p->vs == vs; }
/* which element of a vertex goes to which register (-1: none) */
void rx_sm_vbegin(RXDEV *d, const void *q, signed char *reg)
{
    const RXSM *p = (const RXSM *)q; const RXDECL *e = d->s.decl; int i, k, c;
    begin(d, p);
    for (i = 0; i < p->nin; i++) for (c = 0; c < 4; c++) g_f->fill(g_side[1]->r[SMR_IN + p->in[i].reg][c], c == 3 ? 1.0f : 0, SMN);          /* (what the vertices do not have) */
    for (i = 0; i < e->n; i++) { reg[i] = -1; for (k = 0; k < p->nin; k++) if (p->in[k].usage == e->e[i].Usage && p->in[k].index == e->e[i].UsageIndex) { reg[i] = (signed char)p->in[k].reg; break; } }
}
float *rx_sm_vinput(int reg, int c) { return g_side[1]->r[SMR_IN + reg][c]; }
#define APART(o) (((o).usage == 0 && (o).index == 0) || (o).usage == 4)            /* position and point size */
/* up to 64 vertices; what a pixel shader reads later is found by outslot() */
void rx_sm_vrun(const void *q, RXV *o, float *psize, int n, int fixed)          /* fixed: no shader follows, the texture stages want colours and coordinates in their places */
{
    const RXSM *p = (const RXSM *)q; SMSIDE *g = g_side[1]; SMROW (*r)[4] = g->r; int i, k, c, slot = 0;
    for (k = 0; k < p->nout; k++) for (c = 0; c < 4; c++) g_f->fill(r[SMR_OUT + p->out[k].reg][c], 0, SMN);
    for (i = 0; i < SMN; i++) g->x.kill[i] = -1;
    g->x.n = (n + 3) & ~3; g_f->run(&p->p, &g->x);
    for (k = 0; k < p->nout; k++) {
        SMROW *w = r[SMR_OUT + p->out[k].reg]; const int m = p->out[k].mask;
        if (p->out[k].usage == 0 && p->out[k].index == 0) { for (i = 0; i < n; i++) { o[i].x = w[0][i]; o[i].y = w[1][i]; o[i].z = w[2][i]; o[i].q = w[3][i]; } }
        else if (p->out[k].usage == 4) { for (c = 0; c < 4; c++) if (m >> c & 1) break; for (i = 0; i < n; i++) psize[i] = w[c & 3][i]; }
    }
    if (fixed) {
        for (i = 0; i < n; i++) { o[i].d[0] = o[i].d[1] = o[i].d[2] = o[i].d[3] = 255.0f; o[i].s[0] = o[i].s[1] = o[i].s[2] = 0; o[i].s[3] = 255.0f; memset(o[i].t, 0, sizeof o[i].t); }
        for (k = 0; k < p->nout; k++) {
            SMROW *w = r[SMR_OUT + p->out[k].reg]; const int u = p->out[k].usage, x = p->out[k].index;
            for (i = 0; i < n; i++) for (c = 0; c < 4; c++) if (p->out[k].mask >> c & 1) {
                const float v = w[c][i];
                if (u == 5 && x < 8) o[i].t[x][c] = v; else if (u == 10 && x < 2) (x ? o[i].s : o[i].d)[c < 3 ? 2 - c : 3] = v <= 0 ? 0 : v >= 1 ? 255.0f : v * 255.0f; else if (u == 11) o[i].s[3] = v <= 0 ? 0 : v >= 1 ? 255.0f : v * 255.0f;
            }
        }
        for (i = 0; i < n; i++) { const float *f = o[i].d, *g = o[i].s; o[i].sa = g[3]; o[i].dc = (DWORD)rx_f2i(f[0]) | ((DWORD)rx_f2i(f[1]) << 8) | ((DWORD)rx_f2i(f[2]) << 16) | ((DWORD)rx_f2i(f[3]) << 24); o[i].sc = (DWORD)rx_f2i(g[0]) | ((DWORD)rx_f2i(g[1]) << 8) | ((DWORD)rx_f2i(g[2]) << 16); }
        return;
    }
    for (k = 0; k < p->nout; k++) {              /* the others, register by register as they are: t[0..7], then where the two colours are */
        const int R = p->out[k].reg; int j, seen = 0; if (APART(p->out[k])) continue;
        for (j = 0; j < k; j++) if (p->out[j].reg == R && !APART(p->out[j])) seen = 1;
        if (seen || slot >= 10) continue;
        for (i = 0; i < n; i++) { float *f = slot < 8 ? o[i].t[slot] : slot == 8 ? o[i].d : o[i].s; for (c = 0; c < 4; c++) f[c] = r[SMR_OUT + R][c][i]; }
        slot++;
    }
    for (i = 0; i < n; i++) { o[i].dc = 0; o[i].sc = 0; o[i].sa = 0; if (slot < 9) o[i].d[0] = o[i].d[1] = o[i].d[2] = o[i].d[3] = 0; if (slot < 10) o[i].s[0] = o[i].s[1] = o[i].s[2] = o[i].s[3] = 0; }
}
static int outslot(const RXSM *p, int usage, int index)
{
    int k, slot = 0;
    for (k = 0; k < p->nout; k++) {
        const int R = p->out[k].reg; int j, seen = -1; if (APART(p->out[k])) continue;
        for (j = 0; j < k; j++) if (p->out[j].reg == R && !APART(p->out[j])) { seen = j; break; }
        if (p->out[k].usage == usage && p->out[k].index == index) return seen >= 0 ? outslot(p, p->out[seen].usage, p->out[seen].index) : slot;
        if (seen < 0) slot++;
    }
    return -1;
}

/* ---- pixels ------------------------------------------------------------------------------------------ */
typedef struct { int off; float mul; BYTE reg, c, flat; } VARY;
static struct {
    const RXSM *p; VARY v[48]; SMPLANE pl[48], pq; int nv, nq, qx[16], qy[16], fogoff, srgb; DWORD cov[16];
    float px[SMN + 4], py[SMN + 4]; int fmt[4]; int bf[6]; float bk[4];
} P;
/* before a drawing call: which value of a corner goes where */
void rx_sm_begin(RXDEV *d)
{
    RXRS *r = &d->r; const RXSM *p = (const RXSM *)r->sm, *v = NULL; int i, c, k; const DWORD *rs = d->s.rs;
    if (d->s.vs && rx_sm_is(((RXSH *)d->s.vs)->sm, 1)) v = (const RXSM *)((RXSH *)d->s.vs)->sm;
    begin(d, p); P.p = p; P.nv = 0; P.nq = 0; P.fogoff = -1;
    for (i = 0; i < p->nin; i++) {
        const int u = p->in[i].usage, x = p->in[i].index, R = SMR_IN + p->in[i].reg; int off, bgra = 0; float mul = 1;
        if (v) { k = outslot(v, u, x); off = k < 0 ? -1 : k < 8 ? RXV_F(t) + k * 4 : k == 8 ? RXV_F(d) : RXV_F(s); }
        else if (u == 10 && x < 2) { off = x ? RXV_F(s) : RXV_F(d); bgra = 1; mul = 1.0f / 255; } else if (u == 5 && x < 8) { off = RXV_F(t) + x * 4; r->setmask |= 1 << x; } else off = -1;
        for (c = 0; c < 4; c++) if (p->in[i].mask >> c & 1) {
            if (off < 0) { g_f->fill(g_side[0]->r[R][c], u == 10 && x == 0 ? 1.0f : 0, SMN); continue; }
            if (P.nv < 47) { VARY *w = &P.v[P.nv++]; w->off = off + (bgra && c < 3 ? 2 - c : c); if (bgra && x == 1 && c == 3) w->off = RXV_F(sa); w->mul = mul; w->reg = (BYTE)R; w->c = (BYTE)c; w->flat = (BYTE)(u == 10 && r->flat); }
        }
    }
    if (p->ver < 0x300 && r->fog == 1) P.fogoff = RXV_F(s) + 3;
    if (p->ver >= 0x300) r->fog = 0;
    P.srgb = rs[D3DRS_SRGBWRITEENABLE] != 0;
    P.fmt[0] = r->rt ? texkind(r->rt->fmt) : -1; for (i = 0; i < 3; i++) P.fmt[i + 1] = r->rtx[i] ? texkind(r->rtx[i]->fmt) : -1;
    P.bf[0] = r->bop; P.bf[1] = r->sb; P.bf[2] = r->db; P.bf[3] = r->bopa ? r->bopa : r->bop; P.bf[4] = r->bopa ? r->sba : r->sb; P.bf[5] = r->bopa ? r->dba : r->db;
    P.bk[0] = (float)(r->bfac >> 16 & 255) / 255.0f; P.bk[1] = (float)(r->bfac >> 8 & 255) / 255.0f; P.bk[2] = (float)(r->bfac & 255) / 255.0f; P.bk[3] = (float)(r->bfac >> 24) / 255.0f;
}

/* ---- the shaders that only multiply ------------------------------------------------------------------ */
static struct { struct { int slot, c; float k; } ch[4]; int n; struct { int to, from, u, v; } cp[4]; } E;      /* slot: 0..7 coordinates, 8 the diffuse colour (0..255, b g r a) */
/* before a drawing call: can the texture stages of dxras.c do what this shader does, with the state as it is?  Then they are set.
 * 2: and the corners have to go through rx_sm_corners() */
int rx_sm_easy(RXDEV *d)
{
    RXRS *r = &d->r; const RXSM *p = (const RXSM *)((RXSH *)d->s.ps)->sm, *v = NULL; const DWORD *rs = d->s.rs; int i, k, c, used = 0, set = 0, plain, any = 0; static int off = -1; float f; char b[4];
    if (off < 0) off = GetEnvironmentVariableA("REX_NOEASY", b, sizeof b) != 0;                 /* (to compare the two) */
    if (off || !p || !p->easy || !r->rt || rx_iswide(r->rt->fmt) || rs[D3DRS_SRGBWRITEENABLE] || (r->fog && p->ver < 0x300) || r->ptsprite) return 0;
    if (d->s.vs && rx_sm_is(((RXSH *)d->s.vs)->sm, 1)) v = (const RXSM *)((RXSH *)d->s.vs)->sm;
    E.n = 0;
    for (i = 0; i < p->ntx; i++) { const RXT *x = d->s.tex[p->tx[i].samp]; if (!x || x->x.nface != 1 || x->x.vol || texkind(x->x.fmt) >= 0 || d->s.smp[p->tx[i].samp][D3DSAMP_SRGBTEXTURE]) return 0; }
    /* where an input comes from: the slots of rx_sm_vrun(), or the places a vertex shader 1.x / 2.x and the fixed pipeline fill */
#define INPUT(R, S) { int m_; S = -1; for (m_ = 0; m_ < p->nin; m_++) if (p->in[m_].reg == (R)) { const int u_ = p->in[m_].usage, x_ = p->in[m_].index; if (v) S = outslot(v, u_, x_); else S = u_ == 5 && x_ < 8 ? x_ : u_ == 10 && !x_ ? 8 : 99; break; } if (S < 0 || S > (v ? 7 : 8)) return 0; if (S < 8) { set |= 1 << S; used |= 1 << S; } }
    if (v) for (i = 0; i < v->nout; i++) if (!APART(v->out[i])) { k = outslot(v, v->out[i].usage, v->out[i].index); if (k > 7) return 0; if (k >= 0) used |= 1 << k; }
    for (c = 0; c < 4; c++) {                    /* the colour of the corners, times what is constant */
        E.ch[c].slot = -1; E.ch[c].k = f = 1.0f; if (p->ch[c].zero) { E.ch[c].k = 0; any = 1; continue; }
        for (i = 0; i < p->ch[c].nk; i++) { const int at = p->c[p->ch[c].k[i]]; int m; const float *w = d->s.pc[at < 224 ? at : 0]; for (m = p->ndef - 1; m >= 0; m--) if (p->def[m].c == at) { w = p->def[m].v; break; } f *= w[p->ch[c].kc[i]]; }
        if (!(f >= 0 && f <= 1.0001f)) return 0;
        E.ch[c].k = f; if (f != 1.0f) any = 1;
        if (p->ch[c].in == 255) continue;
        INPUT(p->ch[c].in, k) E.ch[c].slot = k; E.ch[c].c = p->ch[c].c; any |= 2;
        if (r->flat) return 0;                   /* (which corner counts is another matter for coordinates than for colours) */
    }
    plain = 1; for (c = 0; c < 4; c++) if (E.ch[c].slot != 8 || E.ch[c].c != c || E.ch[c].k != 1.0f) plain = 0;
    for (i = 0; i < p->ntx; i++) { INPUT(p->tx[i].in, k) if (k == 8) return 0; }
    for (i = 0; i < p->ntx; i++) {               /* one stage for each texture */
        RXSTG *g = &r->s[i]; const RXT *x = d->s.tex[p->tx[i].samp]; int at, clash = 0; INPUT(p->tx[i].in, at)
        for (k = 0; k < i; k++) if (r->s[k].set == at && (r->s[k].tex->lev[0][0].w != x->x.lev[0][0].w || r->s[k].tex->lev[0][0].h != x->x.lev[0][0].h)) clash = 1;
        if (clash || p->tx[i].u != 0 || p->tx[i].v != 1) {
            const int from = at; for (at = 7; at >= 0 && used >> at & 1; at--) ;
            if (at < 0) return 0;
            used |= 1 << at; E.cp[E.n].to = at; E.cp[E.n].from = from; E.cp[E.n].u = p->tx[i].u; E.cp[E.n++].v = p->tx[i].v;
        }
        rx_stage_tex(d, g, p->tx[i].samp); g->set = at; g->temp = 0; g->ckey = 0; r->proj[i] = r->vproj[i] = 0; g->k = 0;
        g->cop = p->tx[i].carg ? 4 : 3; g->aop = p->tx[i].aarg ? 4 : 3; g->ca[0] = g->aa[0] = 1; g->ca[1] = p->tx[i].carg == 2 ? 0x22 : 2; g->aa[1] = 2; g->ca[2] = g->aa[2] = i ? 1 : 0;
        if (!i && !any) { if (g->cop == 4) g->cop = 2; if (g->aop == 4) g->aop = 2; }        /* (nothing but the texture) */
        g->same = g->cop == g->aop && g->ca[1] == g->aa[1];
    }
    r->nst = p->ntx; r->setmask = set; r->fog = 0; return plain && !E.n ? 1 : 2;
}
#define COLOUR(o, c) (E.ch[c].slot == 8 ? (o).d[at[E.ch[c].c]] * (1.0f / 255.0f) : (o).t[E.ch[c].slot][E.ch[c].c])
/* the corners as a vertex shader has made them, for the stages; 0: a colour beyond 0..1 - the shader itself has to do it */
int rx_sm_corners(RXV *o, UINT n)
{
    UINT i; int k, c; static const BYTE at[4] = { 2, 1, 0, 3 };
    for (i = 0; i < n; i++) for (c = 0; c < 4; c++) if (E.ch[c].slot >= 0) { const float v = COLOUR(o[i], c); if (!(v >= -0.0001f && v <= 1.0001f)) return 0; }
    for (i = 0; i < n; i++) {
        float w[4]; DWORD dc = 0;
        for (c = 0; c < 4; c++) { float v = E.ch[c].k; if (E.ch[c].slot >= 0) v *= COLOUR(o[i], c); v = v < 0 ? 0 : v > 1.0f ? 255.0f : v * 255.0f; w[at[c]] = v; }
        for (c = 0; c < 4; c++) { o[i].d[c] = w[c]; dc |= (DWORD)rx_f2i(w[c]) << (c * 8); }
        o[i].dc = dc; for (k = 0; k < E.n; k++) { const float u = o[i].t[E.cp[k].from][E.cp[k].u], v = o[i].t[E.cp[k].from][E.cp[k].v]; o[i].t[E.cp[k].to][0] = u; o[i].t[E.cp[k].to][1] = v; }
    }
    return 1;
}
static int count(const int *m, int n) { int i, k = 0; for (i = 0; i < n; i++) k -= m[i]; return k; }
static void target(RXRS *r, RXLEV *t, int fmt, SMROW *col, const int *m, int n, DWORD cwm)         /* one render target */
{
    static DWORD o[SMN], w[SMN]; static BYTE mb[SMN]; static BYTE *at[SMN]; int i; const DWORD keep = r->cwm;
    if (!cwm || r->blend == 8) return;
    if (fmt < 0) {
        const RXFMT *f = rx_fmt(t->fmt); const int bs = f ? f->bits / 8 : 0; if (!bs) return;
        g_f->pack(col, o, n, P.srgb);
        for (i = 0; i < n; i++) { mb[i] = (BYTE)(m[i] != 0); at[i] = t->bits + (P.qy[i >> 2] + (i >> 1 & 1)) * t->pitch + (P.qx[i >> 2] + (i & 1)) * bs; }
        r->cwm = cwm;
        if (t->fmt == RXF_A8R8G8B8 || t->fmt == RXF_X8R8G8B8) {
            if (!r->blend && cwm == 0xFFFFFFFFUL) { for (i = 0; i < n; i++) if (mb[i]) *(DWORD *)at[i] = o[i]; }
            else { for (i = 0; i < n; i++) w[i] = mb[i] ? *(DWORD *)at[i] : 0; rx_out32(r, w, o, mb, n); for (i = 0; i < n; i++) if (mb[i]) *(DWORD *)at[i] = w[i]; }
        } else for (i = 0; i < n; i++) if (mb[i]) { rx_to32(t->fmt, at[i], w, 1, NULL); rx_out32(r, w, o + i, mb + i, 1); rx_from32(t->fmt, w, at[i], 1); }
        r->cwm = keep; return;
    }
    {
        static BYTE raw[4 * sizeof(SMROW) + 16]; SMROW *old = (SMROW *)(((DWORD)raw + 15) & ~15UL); const int sz = rx_fmt(t->fmt)->bits / 8; int c;
        for (i = 0; i < n; i++) at[i] = m[i] ? t->bits + (P.qy[i >> 2] + (i >> 1 & 1)) * t->pitch + (P.qx[i >> 2] + (i & 1)) * sz : NULL;
        if (r->blend || cwm != 0xFFFFFFFFUL) {
            g_f->fetch(fmt, (void *)at, old, n);
            if (r->blend) g_f->blend(col, old, P.bf, P.bk, n);
            for (c = 0; c < 4; c++) if (!(cwm >> (c == 3 ? 24 : 16 - 8 * c) & 1)) memcpy(col[c], old[c], n * 4);
        }
        g_f->store(fmt, (void *)at, col, m, n);
    }
}
static void flush(RXRS *r)
{
    SMSIDE *g = g_side[0]; SMROW (*R)[4] = g->r; const RXSM *p = P.p; const int n = P.nq * 4; int *m = g->x.kill, i, k; DWORD zz[SMN], *zp[SMN]; RXLEV *zb = r->zb && (r->ztest || r->stencil || r->zwrite) ? r->zb : NULL; float *px = (float *)(((DWORD)P.px + 15) & ~15UL), *py = (float *)(((DWORD)P.py + 15) & ~15UL), *w = R[SMR_S1][0];
    if (!n) return;
    P.nq = 0;
    for (i = 0; i < n; i++) {
        const int x = P.qx[i >> 2] + (i & 1), y = P.qy[i >> 2] + (i >> 1 & 1); m[i] = P.cov[i >> 2] >> (i & 3) & 1 ? -1 : 0; px[i] = (float)x - r->x0; py[i] = (float)y - r->y0;
        if (zb || r->fog > 1) { __int64 z = r->zc + r->zx * x + r->zy * y; zz[i] = (DWORD)(z >> 31) & 0xFFFFFF00UL; zp[i] = zb && m[i] ? (DWORD *)(zb->bits + y * zb->pitch) + x : zz + i; }
    }
#define ZTEST { const int f = r->zfunc; for (i = 0; i < n; i++) if (m[i] && !rx_cmpf(f, zz[i], *zp[i] & 0xFFFFFF00UL)) m[i] = 0; if (!count(m, n)) return; }
    if (zb && r->ztest && !p->p.depth && !r->stencil) ZTEST
    g_f->persp(&P.pq, px, py, w, n);
    for (k = 0; k < P.nv; k++) { const VARY *v = &P.v[k]; g_f->plane(&P.pl[k], px, py, v->flat ? NULL : w, R[v->reg][v->c], n); }
    if (p->pos & 1) for (i = 0; i < n; i++) { R[SMR_POS][0][i] = (float)(P.qx[i >> 2] + (i & 1)); R[SMR_POS][1][i] = (float)(P.qy[i >> 2] + (i >> 1 & 1)); R[SMR_POS][2][i] = R[SMR_POS][3][i] = 0; }
    if (p->pos & 2) for (k = 0; k < 4; k++) g_f->fill(R[SMR_FACE][k], r->back ? -1.0f : 1.0f, SMN);
    g->x.n = n; g_f->run(&p->p, &g->x);
    if (r->atest && r->atest != 8) { const float *a = R[SMR_OUT][3]; if (r->atest == 1) return; for (i = 0; i < n; i++) if (m[i]) { float v = a[i] * 255.0f; DWORD q = v <= 0 ? 0 : v >= 255.0f ? 255UL : (DWORD)rx_f2i(v); if (!rx_cmpf(r->atest, q, (DWORD)r->aref)) m[i] = 0; } }
    if ((p->p.kills || r->atest) && !count(m, n)) return;
    if (zb && p->p.depth) { const float *z = R[SMR_DEPTH][0]; for (i = 0; i < n; i++) { float v = z[i] > 0 ? z[i] < 1 ? z[i] : 1.0f : 0; zz[i] = ((DWORD)rx_f2i(v * RX_ZSCALE) << 1) & 0xFFFFFF00UL; } if (r->ztest && !r->stencil) ZTEST }
    if (zb && r->stencil) {
        const RXSTC *s = &r->st[r->twoside && r->back];
        for (i = 0; i < n; i++) if (m[i]) {
            const DWORD o = *zp[i]; BYTE v = (BYTE)o, nv; int ok = 0;
            if (!rx_cmpf(s->func, s->ref & s->mask, v & s->mask)) nv = rx_sop(s->fail, v, s->ref); else if (r->ztest && !rx_cmpf(r->zfunc, zz[i], o & 0xFFFFFF00UL)) nv = rx_sop(s->zfail, v, s->ref); else { nv = rx_sop(s->pass, v, s->ref); ok = 1; }
            nv = (BYTE)((v & ~s->wmask) | (nv & s->wmask)); *zp[i] = (ok && r->zwrite ? zz[i] : o & 0xFFFFFF00UL) | nv; if (!ok) m[i] = 0;
        }
        if (!count(m, n)) return;
    } else if (zb && r->zwrite) for (i = 0; i < n; i++) if (m[i]) *zp[i] = zz[i] | (*zp[i] & 0xFF);
    if (rx_counting) rx_drawn += (DWORD)count(m, n);
    if (r->fog) {                                /* (up to version 2.x; 3.0 does its own) */
        const float fr = (float)(r->fogc >> 16 & 255) / 255.0f, fg = (float)(r->fogc >> 8 & 255) / 255.0f, fb = (float)(r->fogc & 255) / 255.0f; float *a = R[SMR_OUT][0], *b = R[SMR_OUT][1], *c = R[SMR_OUT][2], *f = R[SMR_S1][1];
        if (r->fog == 1) { g_f->plane(&P.pl[47], px, py, w, f, n); for (i = 0; i < n; i++) f[i] *= 1.0f / 255; } else for (i = 0; i < n; i++) f[i] = rx_fogf(r, r->fog == 2 ? w[i] : (float)((int)(zz[i] >> 1) * (1.0 / RX_ZSCALE)));
        for (i = 0; i < n; i++) { const float q = f[i] < 0 ? 0 : f[i] > 1 ? 1 : f[i]; float v = a[i] > 1 ? 1 : a[i]; a[i] = fr + (v - fr) * q; v = b[i] > 1 ? 1 : b[i]; b[i] = fg + (v - fg) * q; v = c[i] > 1 ? 1 : c[i]; c[i] = fb + (v - fb) * q; }
    }
    if (r->rt) target(r, r->rt, P.fmt[0], R[SMR_OUT], m, n, r->cwm);
    for (k = 0; k < 3; k++) if (r->rtx[k] && p->colours >> (k + 1) & 1) target(r, r->rtx[k], P.fmt[k + 1], R[SMR_OUT + 1 + k], m, n, r->cwmx[k]);
}
static void pair(RXRS *r, int y, const int *xa, const int *xb)           /* two lines from y (even) on */
{
    int x = RX_MIN(xa[0], xa[1]) & ~1, e = RX_MAX(xb[0], xb[1]);
    for (; x < e; x += 2) {
        DWORD c = 0; int k; for (k = 0; k < 2; k++) { if (x >= xa[k] && x < xb[k]) c |= 1UL << (k * 2); if (x + 1 >= xa[k] && x + 1 < xb[k]) c |= 2UL << (k * 2); }
        if (!c) continue;
        P.qx[P.nq] = x; P.qy[P.nq] = y; P.cov[P.nq] = c; if (++P.nq == 16) flush(r);
    }
}
static void triangle(RXRS *r, const RXV *a, const RXV *b, const RXV *c)          /* (rx_tri has looked at its side already) */
{
    const RXV *t = a, *m = b, *u = c, *h; int ys, ym, ye, y, XL, XR, dL, dR, X, dX, right, set = 0, xa[2], xb[2], cur = -1;
    if (m->Y < t->Y) { h = t; t = m; m = h; }
    if (u->Y < t->Y) { h = t; t = u; u = h; }
    if (u->Y < m->Y) { h = m; m = u; u = h; }
    ys = (t->Y + 255) >> 8; ym = (m->Y + 255) >> 8; ye = (u->Y + 255) >> 8;
    if (ys < r->clip.top) ys = r->clip.top;
    if (ye > r->clip.bottom) ye = r->clip.bottom;
    if (ys >= ye) return;
    rx_edge(t, u, ys, &X, &dX);
    right = cros(m->X - t->X, u->Y - t->Y, u->X - t->X, m->Y - t->Y) > 0;
    for (y = ys; y < ye; ) {
        int top = y < ym, yb = top ? RX_MIN(ym, ye) : ye;
        if (top) rx_edge(t, m, y, right ? &XR : &XL, right ? &dR : &dL); else rx_edge(m, u, y, right ? &XR : &XL, right ? &dR : &dL);
        if (right) { XL = X; dL = dX; } else { XR = X; dR = dX; }
        for (; y < yb; y++, XL += dL, XR += dR) {
            int x0 = (XL + 65535) >> 16, x1 = (XR + 65535) >> 16;
            if (x0 < r->clip.left) x0 = r->clip.left;
            if (x1 > r->clip.right) x1 = r->clip.right;
            if (x0 >= x1) continue;
            if (!set) {                          /* how everything changes across the triangle */
                const float bx = (float)(b->X - a->X), by = (float)(b->Y - a->Y), cx = (float)(c->X - a->X), cy = (float)(c->Y - a->Y), k = (float)(256.0 / ((double)bx * cy - (double)cx * by)), X1 = bx * k, Y1 = by * k, X2 = cx * k, Y2 = cy * k; int j;
                set = 1; r->x0 = a->X * (1.0f / 256.0f); r->y0 = a->Y * (1.0f / 256.0f); rx_zsetup(r, a, b, c);
#define PLANE(o, V0, VB, VC) { const float v0_ = (V0), v1_ = (VB) - v0_, v2_ = (VC) - v0_; (o)->v = v0_; (o)->dx = v1_ * Y2 - v2_ * Y1; (o)->dy = v2_ * X1 - v1_ * X2; }
                PLANE(&P.pq, a->q, b->q, c->q)
                for (j = 0; j < P.nv; j++) { const VARY *v = &P.v[j]; const float p0 = ((const float *)a)[v->off] * v->mul, p1 = ((const float *)b)[v->off] * v->mul, p2 = ((const float *)c)[v->off] * v->mul; if (v->flat) { P.pl[j].v = p0; P.pl[j].dx = P.pl[j].dy = 0; } else PLANE(&P.pl[j], p0 * a->q, p1 * b->q, p2 * c->q) }
                if (P.fogoff >= 0) PLANE(&P.pl[47], ((const float *)a)[P.fogoff] * a->q, ((const float *)b)[P.fogoff] * b->q, ((const float *)c)[P.fogoff] * c->q)
            }
            if ((y & ~1) != cur) { if (cur >= 0) pair(r, cur, xa, xb); cur = y & ~1; xa[0] = xa[1] = 0x7FFF; xb[0] = xb[1] = 0; }
            xa[y & 1] = x0; xb[y & 1] = x1;
        }
        if (right) X = XL; else X = XR;
    }
    if (cur >= 0) pair(r, cur, xa, xb);
    flush(r);
}
/* one pixel with the values of v: lines, points */
static void onedot(RXRS *r, const RXV *v, int x, int y)
{
    int j; r->x0 = (float)x; r->y0 = (float)y; r->back = 0; rx_zone(r, v->z);
    P.pq.v = v->q != 0 ? v->q : 1.0f; P.pq.dx = P.pq.dy = 0;
    for (j = 0; j < P.nv; j++) { const VARY *w = &P.v[j]; P.pl[j].v = ((const float *)v)[w->off] * w->mul * (w->flat ? 1.0f : P.pq.v); P.pl[j].dx = P.pl[j].dy = 0; }
    if (P.fogoff >= 0) { P.pl[47].v = ((const float *)v)[P.fogoff] * P.pq.v; P.pl[47].dx = P.pl[47].dy = 0; }
    P.qx[0] = x & ~1; P.qy[0] = y & ~1; P.cov[0] = 1UL << ((x & 1) + 2 * (y & 1)); P.nq = 1; flush(r);
}
