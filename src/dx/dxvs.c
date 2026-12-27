/*
 * dxvs.c - RetroExtender DirectX: vertex shaders
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A vertex shader becomes a list of instructions whose registers are places in
 * one block of floats, so that running it is nothing but arithmetic.  Straight
 * programs (all of version 1, most of version 2) are turned into machine code
 * for the FPU (compile()); the rare instructions and those with branches are
 * done by step().  Versions 1.0, 1.1, 2.0 and 2.x; no 3.0 (its texture reads
 * and indexed outputs are not there).
 */
#include <math.h>
#include "dxsh.h"

/* ---- registers ------------------------------------------------------------------
 * One block for all devices: a draw call fills in constants and inputs before
 * it runs anything.  Around the constants lie as many rows of zeros as an
 * address register can reach, which is what a read outside of them gives. */
enum { R_TEMP = 0, R_IN = 32, R_POS = 48, R_FOG, R_PTS, R_D0, R_D1, R_T0, R_ADDR = 61, R_ZERO = 63, R_C = 64 + 256, R_ALL = 64 + 768 };
static float g_r[R_ALL][4]; static int g_a[4], g_al; static BYTE g_p[4];      /* a0, aL, p0 */

typedef struct { const float *p; BYTE sw[4], neg, abs, rel, relsw; } VSRC;     /* rel: 1 a0, 2 aL */
typedef struct { WORD op; BYTE mask, sat, ns, spec, pred, prsw[4], prnot; int to; float *d; VSRC s[3]; } VINS;          /* to: where a branch goes; for i# and b# their number */
struct RXVS {
    int n, len, straight, ndef, nin, rel; VINS *i; struct { int c; float v[4]; } *def; int defi[16][4], defb[16]; WORD hasi, hasb;
    struct { BYTE reg, usage, index; } in[16]; int maxc;
    BYTE *code; DWORD ncode;                                     /* machine code, NULL: step() for everything */
};
typedef struct RXVS RXVS;

static float *regp(const SHREG *r)
{
    switch (r->type) {
    case SR_TEMP: return g_r[R_TEMP + (r->num & 31)]; case SR_INPUT: return g_r[R_IN + (r->num & 15)]; case SR_CONST: return g_r[R_C + (r->num & 255)]; case SR_ADDR: return g_r[R_ADDR];
    case SR_RAST: return g_r[R_POS + (r->num < 3 ? r->num : 0)]; case SR_ATTR: return g_r[R_D0 + (r->num & 1)]; case SR_TEXOUT: return g_r[R_T0 + (r->num & 7)]; default: return g_r[R_ZERO];
    }
}

/* ---- one instruction ------------------------------------------------------------------- */
static float ipart(float v) { int i = rx_f2i(v); if ((float)i > v) i--; return v > -2e9f && v < 2e9f ? (float)i : v; }          /* the next whole number below */
#define BASE(k) (I->s[k].rel ? I->s[k].p + 4 * (I->s[k].rel == 1 ? g_a[I->s[k].relsw] : g_al) : I->s[k].p)
static float get1(const VSRC *s, const float *b, int c) { float v = b[s->sw[c]]; if (s->abs && v < 0) v = -v; return s->neg ? -v : v; }
#define S(k, c) get1(&I->s[k], b[k], c)
#define EVERY(X) for (c = 0; c < 4; c++) if (m >> c & 1) t[c] = (X);
static float dot(const VINS *I, const float *const *b, int row, int n) { float v = S(0, 0) * get1(&I->s[1], b[1] + row * 4, 0) + S(0, 1) * get1(&I->s[1], b[1] + row * 4, 1) + S(0, 2) * get1(&I->s[1], b[1] + row * 4, 2); return n == 4 ? v + S(0, 3) * get1(&I->s[1], b[1] + row * 4, 3) : v; }
static float big(float v) { return v > 3.402823466e+38f ? 3.402823466e+38f : v; }
static float power(float a, float b) { return a <= 0 ? (b == 0 ? 1.0f : 0.0f) : big((float)pow(a, b)); }
static void step(const VINS *I)
{
    float t[4], v, w; const float *b[3]; int c, k; const int m = I->mask;
    for (k = 0; k < I->ns && k < 3; k++) b[k] = BASE(k);
    switch (I->op) {
    case SH_MOV: if (I->d == g_r[R_ADDR]) { v = ipart(S(0, 0)); g_a[0] = v < -256 ? -256 : v > 255 ? 255 : (int)v; return; } EVERY(S(0, c)) break;
    case SH_MOVA: for (c = 0; c < 4; c++) if (m >> c & 1) { v = S(0, c); k = v < -256 ? -256 : v > 255 ? 255 : rx_f2i(v); g_a[c] = k; } return;
    case SH_ADD: EVERY(S(0, c) + S(1, c)) break; case SH_SUB: EVERY(S(0, c) - S(1, c)) break; case SH_MUL: EVERY(S(0, c) * S(1, c)) break; case SH_MAD: EVERY(S(0, c) * S(1, c) + S(2, c)) break;
    case SH_MIN: EVERY(S(0, c) < S(1, c) ? S(0, c) : S(1, c)) break; case SH_MAX: EVERY(S(0, c) >= S(1, c) ? S(0, c) : S(1, c)) break; case SH_SLT: EVERY(S(0, c) < S(1, c) ? 1.0f : 0.0f) break; case SH_SGE: EVERY(S(0, c) >= S(1, c) ? 1.0f : 0.0f) break;
    case SH_LRP: EVERY(S(0, c) * (S(1, c) - S(2, c)) + S(2, c)) break; case SH_FRC: EVERY(S(0, c) - ipart(S(0, c))) break; case SH_ABS: EVERY(S(0, c) < 0 ? -S(0, c) : S(0, c)) break;
    case SH_SGN: EVERY(S(0, c) < 0 ? -1.0f : S(0, c) > 0 ? 1.0f : 0.0f) break;
    case SH_DP3: v = dot(I, b, 0, 3); EVERY(v) break; case SH_DP4: v = dot(I, b, 0, 4); EVERY(v) break;
    case SH_M4X4: EVERY(dot(I, b, c, 4)) break; case SH_M4X3: EVERY(dot(I, b, c, 4)) break; case SH_M3X4: case SH_M3X3: case SH_M3X2: EVERY(dot(I, b, c, 3)) break;
    case SH_RCP: v = S(0, 3); v = v == 0 ? 3.402823466e+38f : 1.0f / v; EVERY(v) break;
    case SH_RSQ: v = S(0, 3); if (v < 0) v = -v; v = v == 0 ? 3.402823466e+38f : 1.0f / (float)sqrt(v); EVERY(v) break;
    case SH_EXP: v = S(0, 3); v = v < -126 ? 0 : v > 128 ? 3.402823466e+38f : (float)pow(2.0, v); EVERY(v) break;
    case SH_LOG: v = S(0, 3); if (v < 0) v = -v; v = v == 0 ? -3.402823466e+38f : (float)(log(v) * 1.4426950408889634); EVERY(v) break;
    case SH_EXPP: v = S(0, 3); w = ipart(v); t[0] = w < -126 ? 0 : w > 127 ? 3.402823466e+38f : (float)pow(2.0, w); t[1] = v - w; t[2] = v < -126 ? 0 : v > 128 ? 3.402823466e+38f : (float)pow(2.0, v); t[3] = 1.0f; if (I->spec == 2) t[0] = t[1] = t[3] = t[2]; break;
    case SH_LOGP: v = S(0, 3); if (v < 0) v = -v; if (v == 0) { t[0] = t[2] = -3.402823466e+38f; t[1] = 1.0f; } else { t[2] = (float)(log(v) * 1.4426950408889634); t[0] = ipart(t[2]); t[1] = v / (float)pow(2.0, t[0]); } t[3] = 1.0f; if (I->spec == 2) t[0] = t[1] = t[3] = t[2]; break;
    case SH_LIT: v = S(0, 0); w = S(0, 1); t[0] = t[3] = 1.0f; t[1] = v > 0 ? v : 0; t[2] = 0; if (v > 0 && w > 0) { float e = S(0, 3); t[2] = power(w, e < -127.9961f ? -127.9961f : e > 127.9961f ? 127.9961f : e); } break;
    case SH_DST: t[0] = 1.0f; t[1] = S(0, 1) * S(1, 1); t[2] = S(0, 2); t[3] = S(1, 3); break;
    case SH_POW: v = S(0, 3); v = power(v < 0 ? -v : v, S(1, 3)); EVERY(v) break;
    case SH_CRS: t[0] = S(0, 1) * S(1, 2) - S(0, 2) * S(1, 1); t[1] = S(0, 2) * S(1, 0) - S(0, 0) * S(1, 2); t[2] = S(0, 0) * S(1, 1) - S(0, 1) * S(1, 0); t[3] = 0; break;
    case SH_NRM: v = S(0, 0) * S(0, 0) + S(0, 1) * S(0, 1) + S(0, 2) * S(0, 2); v = v == 0 ? 3.402823466e+38f : 1.0f / (float)sqrt(v); EVERY(S(0, c) * v) break;
    case SH_SINCOS: v = S(0, 3); t[0] = (float)cos(v); t[1] = (float)sin(v); t[2] = t[3] = 0; break;
    case SH_SETP: for (c = 0; c < 4; c++) if (m >> c & 1) { v = S(0, c); w = S(1, c); g_p[c] = (BYTE)((v > w && (I->spec & 1)) || (v == w && (I->spec & 2)) || (v < w && (I->spec & 4))); } return;
    default: return;
    }
    for (c = 0; c < 4; c++) if (m >> c & 1) { if (I->pred && g_p[I->prsw[c]] == I->prnot) continue; I->d[c] = I->sat ? t[c] < 0 ? 0 : t[c] > 1 ? 1 : t[c] : t[c]; }
}
static void __cdecl stepc(const VINS *I) { step(I); }
/* a program with branches */
static void walk(const RXVS *p, const RXSTATE *st)
{
    int pc = 0, sp = 0, ls = 0, guard = 65536, ret[4]; struct { int top, left, al, step; } l[4];
#define INT(n, k) (p->hasi >> (n) & 1 ? p->defi[n][k] : st->vi[n][k])
#define BOOLC(n) ((p->hasb >> (n) & 1 ? p->defb[n] : st->vb[n]) != 0)
#define CMP2 (v = get1(&I->s[0], BASE(0), 0), w = get1(&I->s[1], BASE(1), 0), (v > w && (I->spec & 1)) || (v == w && (I->spec & 2)) || (v < w && (I->spec & 4)))
    while (pc < p->n && guard-- > 0) {
        const VINS *I = &p->i[pc++]; float v, w; int k;
        switch (I->op) {
        case SH_IF: if (I->prsw[3] ? g_p[I->prsw[0]] == I->prnot : BOOLC(I->mask) == I->prnot) pc = I->to; break;
        case SH_IFC: if (!CMP2) pc = I->to; break;
        case SH_ELSE: pc = I->to; break; case SH_ENDIF: case SH_LABEL: if (I->op == SH_LABEL) { if (!sp) return; pc = ret[--sp]; } break;
        case SH_CALL: if (sp == 4) return; ret[sp++] = pc; pc = I->to; break;
        case SH_CALLNZ: if (I->prsw[3] ? g_p[I->prsw[0]] != I->prnot : BOOLC(I->mask) != I->prnot) { if (sp == 4) return; ret[sp++] = pc; pc = I->to; } break;
        case SH_RET: if (!sp) return; pc = ret[--sp]; break;
        case SH_LOOP: case SH_REP:
            if (ls == 4) return;
            k = INT(I->mask, 0); if (k <= 0) { pc = I->to; break; }
            l[ls].top = pc; l[ls].left = k; l[ls].al = g_al; l[ls].step = I->op == SH_LOOP ? INT(I->mask, 2) : 0; if (I->op == SH_LOOP) g_al = INT(I->mask, 1); ls++; break;
        case SH_ENDLOOP: case SH_ENDREP: if (!ls) return; g_al += l[ls - 1].step; if (g_al > 255) g_al = 255; else if (g_al < -256) g_al = -256; if (--l[ls - 1].left > 0) pc = l[ls - 1].top; else g_al = l[--ls].al; break;
        case SH_BREAKC: if (!CMP2) break; goto out; case SH_BREAKP: if (g_p[I->prsw[0]] == I->prnot) break; goto out;
        case SH_BREAK: out: if (!ls) return; g_al = l[--ls].al; pc = I->to; break;
        default: step(I);
        }
    }
}

/* ---- machine code for a straight program ----------------------------------------------------- */
/* Everything the FPU does lies in memory at known places: fld, fmul, fadd,
 * fstp with a 32-bit address each.  A result is stored when all of its parts
 * are there, for a source may be the destination. */
#if defined(__WATCOMC__) || (defined(__GNUC__) && defined(__i386__))
typedef struct { BYTE *p, *end; } EM;
static void e1(EM *e, int b) { if (e->p < e->end) *e->p++ = (BYTE)b; }
static void e4(EM *e, DWORD v) { e1(e, (int)v); e1(e, (int)(v >> 8)); e1(e, (int)(v >> 16)); e1(e, (int)(v >> 24)); }
static void fmem(EM *e, int op, int ext, const float *a, int rel) { e1(e, op); e1(e, ext << 3 | (rel ? 0x80 : 0x05)); e4(e, (DWORD)a); }      /* [a], or [eax + a] */
static void addr(EM *e, const VSRC *s) { if (!s->rel) return; e1(e, 0xA1); e4(e, (DWORD)(s->rel == 1 ? &g_a[s->relsw] : &g_al)); e1(e, 0xC1); e1(e, 0xE0); e1(e, 4); }           /* mov eax, [a0]; shl eax, 4 */
static void load(EM *e, const VSRC *s, int c, int row) { addr(e, s); fmem(e, 0xD9, 0, s->p + row * 4 + s->sw[c], s->rel); if (s->abs) { e1(e, 0xD9); e1(e, 0xE1); } if (s->neg) { e1(e, 0xD9); e1(e, 0xE0); } }
/* st = st op source: 0 add, 1 mul, 4 sub */
static void arith(EM *e, int op, const VSRC *s, int c, int row)
{
    if (s->abs) { load(e, s, c, row); e1(e, 0xDE); e1(e, op == 1 ? 0xC9 : op == 4 ? 0xE9 : 0xC1); return; }
    if (s->neg && op == 0) op = 4; else if (s->neg && op == 4) op = 0;
    addr(e, s); fmem(e, 0xD8, op, s->p + row * 4 + s->sw[c], s->rel); if (s->neg && op == 1) { e1(e, 0xD9); e1(e, 0xE0); }
}
static void dots(EM *e, const VINS *I, int row, int n)
{
    int c; for (c = 0; c < n; c++) { load(e, &I->s[0], c, 0); arith(e, 1, &I->s[1], c, row); if (c) { e1(e, 0xDE); e1(e, 0xC1); } }
}
static void call1(EM *e, const VINS *I) { e1(e, 0x68); e4(e, (DWORD)I); e1(e, 0xB8); e4(e, (DWORD)stepc); e1(e, 0xFF); e1(e, 0xD0); e1(e, 0x83); e1(e, 0xC4); e1(e, 4); }                      /* push I; mov eax, stepc; call eax; add esp, 4 */
typedef void (__cdecl *VSCODE)(void);
static void compile(RXVS *p)
{
    EM e; int i, c, k, n; DWORD room = (DWORD)p->n * 260 + 64;
    p->code = (BYTE *)VirtualAlloc(NULL, room, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (!p->code) return;
    e.p = p->code; e.end = e.p + room;
    for (i = 0; i < p->n; i++) {
        const VINS *I = &p->i[i]; const int m = I->mask;
        if (I->sat || I->pred || I->d == g_r[R_ADDR]) { call1(&e, I); continue; }
        switch (I->op) {
        case SH_MOV: case SH_ADD: case SH_SUB: case SH_MUL: case SH_MAD:
            for (c = n = 0; c < 4; c++) if (m >> c & 1) {
                load(&e, &I->s[0], c, 0);
                if (I->op == SH_MUL || I->op == SH_MAD) arith(&e, 1, &I->s[1], c, 0); else if (I->op != SH_MOV) arith(&e, I->op == SH_ADD ? 0 : 4, &I->s[1], c, 0);
                if (I->op == SH_MAD) arith(&e, 0, &I->s[2], c, 0);
                n++;
            }
            for (c = 3; c >= 0; c--) if (m >> c & 1) fmem(&e, 0xD9, 3, I->d + c, 0);
            break;
        case SH_DP3: case SH_DP4:
            dots(&e, I, 0, I->op == SH_DP3 ? 3 : 4);
            for (c = 0, n = 0; c < 4; c++) if (m >> c & 1) n = c;
            for (c = 0; c < 4; c++) if (m >> c & 1) fmem(&e, 0xD9, c == n ? 3 : 2, I->d + c, 0);
            break;
        case SH_M4X4: case SH_M4X3: case SH_M3X4: case SH_M3X3: case SH_M3X2:
            k = I->op == SH_M4X4 || I->op == SH_M4X3 ? 4 : 3;
            for (c = 0; c < 4; c++) if (m >> c & 1) dots(&e, I, c, k);
            for (c = 3; c >= 0; c--) if (m >> c & 1) fmem(&e, 0xD9, 3, I->d + c, 0);
            break;
        default: call1(&e, I);
        }
    }
    e1(&e, 0xC3); p->ncode = (DWORD)(e.p - p->code);
    if (e.p >= e.end) { VirtualFree(p->code, 0, MEM_RELEASE); p->code = NULL; return; }
    FlushInstructionCache(GetCurrentProcess(), p->code, p->ncode);
}
#else
static void compile(RXVS *p) { (void)p; }
#endif

/* ---- making one from its tokens -------------------------------------------------------------------- */
static void src(VSRC *v, const SHREG *r) { memcpy(v->sw, r->sw, 4); v->p = regp(r); v->neg = r->mod == 1 || r->mod == 12; v->abs = r->mod == 11 || r->mod == 12; v->rel = r->rel ? r->reltype == SR_LOOP ? 2 : 1 : 0; v->relsw = r->relsw; }
void rx_vs_free(void *q)
{
    RXVS *p = (RXVS *)q; if (!p) return;
    if (p->code) VirtualFree(p->code, 0, MEM_RELEASE);
    rx_free(p->i); rx_free(p->def); rx_free(p);
}
void *rx_vs_make(const DWORD *fn, int n, int nine)          /* nine: for Direct3D 9, where logp gives the logarithm in every component */
{
    RXVS *p = (RXVS *)rx_alloc(sizeof *p); int at, l, k, open[16], no = 0, lab[32]; SHI o; const int v = SH_VER(fn[0]);
    if (!p) return NULL;
    p->i = (VINS *)rx_alloc((DWORD)n * sizeof(VINS)); p->def = rx_alloc((DWORD)n * 4 + 32); if (!p->i || !p->def || v >= 0x300) { rx_vs_free(p); return NULL; }
    p->straight = 1; p->maxc = -1; for (k = 0; k < 32; k++) lab[k] = -1;
    for (at = 1; at < n; at += l) {
        VINS *I = &p->i[p->n];
        l = rx_sh_ins(fn[0], fn + at, n - at, &o); if (!l) { rx_vs_free(p); return NULL; }
        if (o.op == SH_END) break;
        if (o.op == SH_NOP || o.op == SH_COMMENT) continue;
        if (o.op == SH_DCL) { if (o.d.type == SR_INPUT && p->nin < 16) { p->in[p->nin].reg = (BYTE)o.d.num; p->in[p->nin].usage = (BYTE)(o.sem & 31); p->in[p->nin++].index = (BYTE)(o.sem >> 16 & 15); } continue; }
        if (o.op == SH_DEF) { p->def[p->ndef].c = o.d.num & 255; memcpy(p->def[p->ndef++].v, o.def.f, 16); continue; }
        if (o.op == SH_DEFI) { memcpy(p->defi[o.d.num & 15], o.def.i, 16); p->hasi |= (WORD)(1 << (o.d.num & 15)); continue; }
        if (o.op == SH_DEFB) { p->defb[o.d.num & 15] = o.def.i[0]; p->hasb |= (WORD)(1 << (o.d.num & 15)); continue; }
        I->op = o.op; I->ns = o.ns > 3 ? 3 : o.ns; I->spec = (BYTE)(o.spec & 7); I->mask = o.d.mask; I->sat = (BYTE)(o.d.mod & 1); I->to = -1;
        if (o.nd) I->d = regp(&o.d);
        if (o.pred) { I->pred = 1; memcpy(I->prsw, o.p.sw, 4); I->prnot = o.p.mod == 13; p->straight = 0; }
        for (k = 0; k < I->ns; k++) {
            const SHREG *s = &o.s[k];
            src(&I->s[k], s); if (s->type == SR_CONST) { int top = s->num + (k && (o.op == SH_M4X4 || o.op == SH_M3X4) ? 3 : k && (o.op == SH_M4X3 || o.op == SH_M3X3) ? 2 : k && o.op == SH_M3X2 ? 1 : 0); if (top > p->maxc) p->maxc = top; if (s->rel) p->maxc = 255; }
        }
        if (o.op == SH_SINCOS || o.op == SH_SGN) I->ns = 1;
        if (((o.op == SH_EXPP || o.op == SH_LOGP) && v >= 0x200) || (o.op == SH_LOGP && nine)) I->spec = 2;
        switch (o.op) {                          /* where the branches go */
        case SH_IF: case SH_CALLNZ: { const SHREG *s = &o.s[o.op == SH_IF ? 0 : 1]; I->mask = (BYTE)(s->num & 15); I->prnot = s->mod == 13; memset(I->prsw, 0, 4); if (s->type == SR_PRED) { I->prsw[0] = s->sw[0]; I->prsw[3] = 1; } if (o.op == SH_CALLNZ) { I->to = o.s[0].num & 31; break; } }
        case SH_IFC: if (no < 16) open[no++] = p->n; break;
        case SH_LOOP: I->mask = (BYTE)(o.s[1].num & 15); if (no < 16) open[no++] = p->n; break;
        case SH_REP: I->mask = (BYTE)(o.s[0].num & 15); if (no < 16) open[no++] = p->n; break;
        case SH_ELSE: if (no) { p->i[open[no - 1]].to = p->n + 1; open[no - 1] = p->n; } break;
        case SH_ENDIF: if (no) p->i[open[--no]].to = p->n + 1; break;
        case SH_ENDLOOP: case SH_ENDREP: if (no) { int a = open[--no], q; p->i[a].to = p->n + 1; for (q = a; q < p->n; q++) if ((p->i[q].op == SH_BREAK || p->i[q].op == SH_BREAKC || p->i[q].op == SH_BREAKP) && p->i[q].to < 0) p->i[q].to = p->n + 1; } break;
        case SH_CALL: I->to = o.s[0].num & 31; break;
        case SH_LABEL: lab[o.s[0].num & 31] = p->n + 1; break;
        case SH_BREAKP: I->prnot = o.s[0].mod == 13; I->prsw[0] = o.s[0].sw[0]; break;
        default: break;
        }
        if ((o.op >= SH_CALL && o.op <= SH_LABEL) || (o.op >= SH_REP && o.op <= SH_BREAKC) || o.op == SH_BREAKP) p->straight = 0;
        p->n++;
    }
    for (k = 0; k < p->n; k++) if (p->i[k].op == SH_CALL || p->i[k].op == SH_CALLNZ) p->i[k].to = lab[p->i[k].to] < 0 ? p->n : lab[p->i[k].to];
    if (p->straight) { char b[8]; if (!GetEnvironmentVariableA("REX_DXNOCODE", b, sizeof b)) compile(p); }
    return p;
}

/* ---- running it ----------------------------------------------------------------------------------------- */
static const RXVS *g_vs; static const RXSTATE *g_st;
/* before a draw call: constants, and which register each element of the vertex goes to (reg[n], -1: not wanted) */
void rx_vs_begin(RXDEV *d, void *q, signed char *reg)
{
    const RXVS *p = (const RXVS *)q; const RXDECL *e = d->s.decl; int i, k;
    g_vs = p; g_st = &d->s;
    if (p->maxc >= 0) memcpy(g_r[R_C], d->s.vc, (p->maxc + 1) * 16);
    for (i = 0; i < p->ndef; i++) memcpy(g_r[R_C + p->def[i].c], p->def[i].v, 16);
    memset(g_r[R_IN], 0, 16 * 16); memset(g_a, 0, sizeof g_a); g_al = 0;
    for (i = 0; i < e->n; i++) {
        reg[i] = -1;
        if (d->ver < 9) { if (e->e[i].Usage == 5) reg[i] = (signed char)e->e[i].UsageIndex; continue; }          /* version 8 names the register */
        for (k = 0; k < p->nin; k++) if (p->in[k].usage == e->e[i].Usage && p->in[k].index == e->e[i].UsageIndex) { reg[i] = (signed char)p->in[k].reg; break; }
    }
}
float *rx_vs_input(int reg) { return g_r[R_IN + reg]; }
void rx_vs_run(RXV *o, float *psize)
{
    int i, k; float v;
    g_r[R_FOG][0] = 0; g_r[R_PTS][0] = -1.0f;             /* (no fog written: all fog, as Wine's tests measured on Windows) */
    g_r[R_D0][0] = g_r[R_D0][1] = g_r[R_D0][2] = g_r[R_D0][3] = 1.0f; memset(g_r[R_D1], 0, 16); memset(g_r[R_T0], 0, 8 * 16);
    if (g_vs->code) ((VSCODE)g_vs->code)(); else if (g_vs->straight) for (i = 0; i < g_vs->n; i++) step(&g_vs->i[i]); else walk(g_vs, g_st);
    o->x = g_r[R_POS][0]; o->y = g_r[R_POS][1]; o->z = g_r[R_POS][2]; o->q = g_r[R_POS][3];
#define C255(V) (v = (V), v > 0 ? v < 1 ? v * 255.0f : 255.0f : 0.0f)
    o->d[0] = C255(g_r[R_D0][2]); o->d[1] = C255(g_r[R_D0][1]); o->d[2] = C255(g_r[R_D0][0]); o->d[3] = C255(g_r[R_D0][3]);
    o->s[0] = C255(g_r[R_D1][2]); o->s[1] = C255(g_r[R_D1][1]); o->s[2] = C255(g_r[R_D1][0]); o->s[3] = C255(g_r[R_FOG][0]);
    o->dc = (DWORD)rx_f2i(o->d[0]) | ((DWORD)rx_f2i(o->d[1]) << 8) | ((DWORD)rx_f2i(o->d[2]) << 16) | ((DWORD)rx_f2i(o->d[3]) << 24);
    o->sc = (DWORD)rx_f2i(o->s[0]) | ((DWORD)rx_f2i(o->s[1]) << 8) | ((DWORD)rx_f2i(o->s[2]) << 16);
    o->sa = C255(g_r[R_D1][3]);
    for (i = 0; i < 8; i++) for (k = 0; k < 4; k++) o->t[i][k] = g_r[R_T0 + i][k];
    if (g_r[R_PTS][0] >= 0) *psize = g_r[R_PTS][0];
}
