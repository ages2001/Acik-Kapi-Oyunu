/*
 * dxsh.c - RetroExtender DirectX: shader programs - reading and checking them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A shader arrives as DWORDs: a version, instructions with their registers,
 * an end mark.  Here they are taken apart (rx_sh_ins), checked against what
 * their version may do (the same checks for Create*Shader and for
 * IDirect3DShaderValidator9), and kept as objects.  dxvs.c runs the vertex
 * shaders, dxps.c the pixel shaders.
 */
#include <stdarg.h>
#include <stdio.h>
#include "dxsh.h"
#include "rexlegacy.h"

/* ---- the instructions: results, sources, versions from - to (0: not there) ---------- */
typedef struct { WORD op; const char *n; BYTE nd, ns; WORD v0, v1, p0, p1; } SHOP;
#define ALL 0x3FF
static const SHOP g_op[] = {
    { SH_NOP, "nop", 0, 0, 0x100, ALL, 0x100, ALL }, { SH_MOV, "mov", 1, 1, 0x100, ALL, 0x100, ALL }, { SH_ADD, "add", 1, 2, 0x100, ALL, 0x100, ALL }, { SH_SUB, "sub", 1, 2, 0x100, ALL, 0x100, ALL },
    { SH_MAD, "mad", 1, 3, 0x100, ALL, 0x100, ALL }, { SH_MUL, "mul", 1, 2, 0x100, ALL, 0x100, ALL }, { SH_RCP, "rcp", 1, 1, 0x100, ALL, 0x200, ALL }, { SH_RSQ, "rsq", 1, 1, 0x100, ALL, 0x200, ALL },
    { SH_DP3, "dp3", 1, 2, 0x100, ALL, 0x100, ALL }, { SH_DP4, "dp4", 1, 2, 0x100, ALL, 0x102, ALL }, { SH_MIN, "min", 1, 2, 0x100, ALL, 0x200, ALL }, { SH_MAX, "max", 1, 2, 0x100, ALL, 0x200, ALL },
    { SH_SLT, "slt", 1, 2, 0x100, ALL, 0, 0 }, { SH_SGE, "sge", 1, 2, 0x100, ALL, 0, 0 }, { SH_EXP, "exp", 1, 1, 0x100, ALL, 0x200, ALL }, { SH_LOG, "log", 1, 1, 0x100, ALL, 0x200, ALL },
    { SH_LIT, "lit", 1, 1, 0x100, ALL, 0, 0 }, { SH_DST, "dst", 1, 2, 0x100, ALL, 0, 0 }, { SH_LRP, "lrp", 1, 3, 0x200, ALL, 0x100, ALL }, { SH_FRC, "frc", 1, 1, 0x100, ALL, 0x200, ALL },
    { SH_M4X4, "m4x4", 1, 2, 0x100, ALL, 0x200, ALL }, { SH_M4X3, "m4x3", 1, 2, 0x100, ALL, 0x200, ALL }, { SH_M3X4, "m3x4", 1, 2, 0x100, ALL, 0x200, ALL }, { SH_M3X3, "m3x3", 1, 2, 0x100, ALL, 0x200, ALL }, { SH_M3X2, "m3x2", 1, 2, 0x100, ALL, 0x200, ALL },
    { SH_CALL, "call", 0, 1, 0x200, ALL, 0x201, ALL }, { SH_CALLNZ, "callnz", 0, 2, 0x200, ALL, 0x201, ALL }, { SH_LOOP, "loop", 0, 2, 0x200, ALL, 0x300, ALL }, { SH_RET, "ret", 0, 0, 0x200, ALL, 0x201, ALL },
    { SH_ENDLOOP, "endloop", 0, 0, 0x200, ALL, 0x300, ALL }, { SH_LABEL, "label", 0, 1, 0x200, ALL, 0x201, ALL }, { SH_DCL, "dcl", 1, 0, 0x100, ALL, 0x200, ALL }, { SH_POW, "pow", 1, 2, 0x200, ALL, 0x200, ALL },
    { SH_CRS, "crs", 1, 2, 0x200, ALL, 0x200, ALL }, { SH_SGN, "sgn", 1, 3, 0x200, ALL, 0, 0 }, { SH_ABS, "abs", 1, 1, 0x200, ALL, 0x200, ALL }, { SH_NRM, "nrm", 1, 1, 0x200, ALL, 0x200, ALL },
    { SH_SINCOS, "sincos", 1, 3, 0x200, 0x2FF, 0x200, 0x2FF }, { SH_SINCOS, "sincos", 1, 1, 0x300, ALL, 0x300, ALL }, { SH_REP, "rep", 0, 1, 0x200, ALL, 0x201, ALL }, { SH_ENDREP, "endrep", 0, 0, 0x200, ALL, 0x201, ALL },
    { SH_IF, "if", 0, 1, 0x200, ALL, 0x201, ALL }, { SH_IFC, "ifc", 0, 2, 0x201, ALL, 0x201, ALL }, { SH_ELSE, "else", 0, 0, 0x200, ALL, 0x201, ALL }, { SH_ENDIF, "endif", 0, 0, 0x200, ALL, 0x201, ALL },
    { SH_BREAK, "break", 0, 0, 0x201, ALL, 0x201, ALL }, { SH_BREAKC, "breakc", 0, 2, 0x201, ALL, 0x201, ALL }, { SH_MOVA, "mova", 1, 1, 0x200, ALL, 0, 0 }, { SH_DEFB, "defb", 1, 0, 0x200, ALL, 0x201, ALL }, { SH_DEFI, "defi", 1, 0, 0x200, ALL, 0x201, ALL },
    { SH_TEXCOORD, "texcoord", 1, 0, 0, 0, 0x100, 0x103 }, { SH_TEXCOORD, "texcrd", 1, 1, 0, 0, 0x104, 0x104 }, { SH_TEXKILL, "texkill", 1, 0, 0, 0, 0x100, ALL },
    { SH_TEX, "tex", 1, 0, 0, 0, 0x100, 0x103 }, { SH_TEX, "texld", 1, 1, 0, 0, 0x104, 0x104 }, { SH_TEX, "texld", 1, 2, 0, 0, 0x200, ALL },
    { SH_TEXBEM, "texbem", 1, 1, 0, 0, 0x100, 0x103 }, { SH_TEXBEML, "texbeml", 1, 1, 0, 0, 0x100, 0x103 }, { SH_TEXREG2AR, "texreg2ar", 1, 1, 0, 0, 0x100, 0x103 }, { SH_TEXREG2GB, "texreg2gb", 1, 1, 0, 0, 0x100, 0x103 },
    { SH_TEXREG2RGB, "texreg2rgb", 1, 1, 0, 0, 0x102, 0x103 }, { SH_TEXM3X2PAD, "texm3x2pad", 1, 1, 0, 0, 0x100, 0x103 }, { SH_TEXM3X2TEX, "texm3x2tex", 1, 1, 0, 0, 0x100, 0x103 },
    { SH_TEXM3X3PAD, "texm3x3pad", 1, 1, 0, 0, 0x100, 0x103 }, { SH_TEXM3X3TEX, "texm3x3tex", 1, 1, 0, 0, 0x100, 0x103 }, { SH_TEXM3X3SPEC, "texm3x3spec", 1, 2, 0, 0, 0x100, 0x103 },
    { SH_TEXM3X3VSPEC, "texm3x3vspec", 1, 1, 0, 0, 0x100, 0x103 }, { SH_EXPP, "expp", 1, 1, 0x100, ALL, 0, 0 }, { SH_LOGP, "logp", 1, 1, 0x100, ALL, 0, 0 }, { SH_CND, "cnd", 1, 3, 0, 0, 0x100, 0x104 },
    { SH_DEF, "def", 1, 0, 0x100, ALL, 0x100, ALL }, { SH_TEXDP3TEX, "texdp3tex", 1, 1, 0, 0, 0x102, 0x103 }, { SH_TEXM3X2DEPTH, "texm3x2depth", 1, 1, 0, 0, 0x103, 0x103 }, { SH_TEXDP3, "texdp3", 1, 1, 0, 0, 0x102, 0x103 },
    { SH_TEXM3X3, "texm3x3", 1, 1, 0, 0, 0x102, 0x103 }, { SH_TEXDEPTH, "texdepth", 1, 0, 0, 0, 0x104, 0x104 }, { SH_CMP, "cmp", 1, 3, 0, 0, 0x102, ALL }, { SH_BEM, "bem", 1, 2, 0, 0, 0x104, 0x104 },
    { SH_DP2ADD, "dp2add", 1, 3, 0, 0, 0x200, ALL }, { SH_DSX, "dsx", 1, 1, 0, 0, 0x201, ALL }, { SH_DSY, "dsy", 1, 1, 0, 0, 0x201, ALL }, { SH_TEXLDD, "texldd", 1, 4, 0, 0, 0x201, ALL },
    { SH_SETP, "setp", 1, 2, 0x201, ALL, 0x201, ALL }, { SH_TEXLDL, "texldl", 1, 2, 0x300, ALL, 0x300, ALL }, { SH_BREAKP, "breakp", 0, 1, 0x201, ALL, 0x201, ALL }, { SH_PHASE, "phase", 0, 0, 0, 0, 0x104, 0x104 }
};
#define NOP_ (sizeof g_op / sizeof g_op[0])
static const SHOP *find(DWORD ver, int op)
{
    int i; const WORD v = (WORD)SH_VER(ver);
    for (i = 0; i < (int)NOP_; i++) if (g_op[i].op == op) { const SHOP *o = &g_op[i]; if (SH_VS(ver) ? o->v0 && v >= o->v0 && v <= o->v1 : o->p0 && v >= o->p0 && v <= o->p1) return o; }
    return NULL;
}
const char *rx_sh_name(DWORD ver, int op) { const SHOP *o = find(ver, op); return o ? o->n : "?"; }

static void reg(DWORD t, SHREG *r, int src)
{
    int i; r->num = (WORD)(t & 0x7FF); r->type = (BYTE)((t >> 28 & 7) | (t >> 8 & 0x18)); r->rel = (BYTE)(t >> 13 & 1); r->reltype = SR_ADDR; r->relnum = 0; r->relsw = 0;
    if (src) { for (i = 0; i < 4; i++) r->sw[i] = (BYTE)(t >> (16 + i * 2) & 3); r->mod = (BYTE)(t >> 24 & 15); r->mask = 15; r->shift = 0; }
    else { r->mask = (BYTE)(t >> 16 & 15); r->mod = (BYTE)(t >> 20 & 15); r->shift = (BYTE)(t >> 24 & 15); for (i = 0; i < 4; i++) r->sw[i] = (BYTE)i; }
    if (r->type >= SR_CONST2 && r->type <= SR_CONST4) { r->num = (WORD)(r->num + 2048 * (r->type - SR_CONST2 + 1)); r->type = SR_CONST; }
}
int rx_sh_ins(DWORD ver, const DWORD *t, int n, SHI *o)
{
    const SHOP *p; int op, i, k = 1, len, two = SH_VER(ver) >= 0x200;
    if (n < 1) return 0;
    memset(o, 0, sizeof *o); op = (int)(t[0] & 0xFFFF); o->op = (WORD)op;
    if (op == SH_END) return o->len = 1;
    if (op == SH_COMMENT) { len = 1 + (int)(t[0] >> 16 & 0x7FFF); return o->len = len <= n ? len : 0; }
    p = find(ver, op); if (!p || t[0] >> 31) return 0;
    o->spec = (BYTE)(t[0] >> 16); o->co = (BYTE)(t[0] >> 30 & 1); o->pred = (BYTE)(t[0] >> 28 & 1); o->nd = p->nd; o->ns = p->ns;
    len = two ? 1 + (int)(t[0] >> 24 & 15) : 0;
    if (op == SH_DCL) { if (n < 3) return 0; o->sem = t[1]; reg(t[2], &o->d, 0); k = 3; }
    else if (op == SH_DEF || op == SH_DEFI) { if (n < 6) return 0; reg(t[1], &o->d, 0); memcpy(&o->def, t + 2, 16); k = 6; }
    else if (op == SH_DEFB) { if (n < 3) return 0; reg(t[1], &o->d, 0); o->def.i[0] = (int)t[2]; k = 3; }
    else {
        if (p->nd) {
            if (k >= n) return 0;
            reg(t[k++], &o->d, 0);
            if (o->d.rel && SH_VER(ver) >= 0x300) { SHREG a; if (k >= n) return 0; reg(t[k++], &a, 1); o->d.reltype = a.type; o->d.relnum = (BYTE)a.num; o->d.relsw = a.sw[0]; }
        }
        if (o->pred) { if (k >= n) return 0; reg(t[k++], &o->p, 1); }
        for (i = 0; i < p->ns; i++) {
            if (op == SH_SGN && two && i && k >= len) break;           /* (the two scratch registers belong to version 2) */
            if (k >= n) return 0;
            reg(t[k++], &o->s[i], 1);
            if (o->s[i].rel && two) { SHREG a; if (k >= n) return 0; reg(t[k++], &a, 1); o->s[i].reltype = a.type; o->s[i].relnum = (BYTE)a.num; o->s[i].relsw = a.sw[0]; }
        }
    }
    if (two && len != k) return 0;
    return o->len = k;
}

/* ---- checking --------------------------------------------------------------------- */
static void bad(SHCHECK *c, int id, const char *fmt, ...)
{
    char b[256]; va_list a;
    c->errors++; if (!c->say) return;
    va_start(a, fmt); vsprintf(b, fmt, a); va_end(a); c->say(c->who, id, b);
}
static int nconst(const SHCHECK *c) { return SH_VS(c->ver) ? SH_VER(c->ver) == 0x101 ? 96 : (c->ver & 0xFF) == 0xFF ? 8192 : 256 : SH_VER(c->ver) < 0x200 ? 8 : SH_VER(c->ver) < 0x300 ? 32 : 224; }
static int ntemp(const SHCHECK *c) { int v = SH_VER(c->ver); return SH_VS(c->ver) ? v < 0x201 ? 12 : 32 : v < 0x104 ? 2 : v == 0x104 ? 6 : v < 0x201 ? 12 : 32; }
int rx_sh_begin(SHCHECK *c, DWORD ver, SHSAY say, void *who)
{
    static const WORD vs[] = { 0x100, 0x101, 0x200, 0x201, 0x2FF, 0x300, 0x3FF, 0 }, ps[] = { 0x100, 0x101, 0x102, 0x103, 0x104, 0x200, 0x201, 0x2FF, 0x300, 0x3FF, 0 }; const WORD *p; 
    memset(c, 0, sizeof *c); c->ver = ver; c->say = say; c->who = who;
    if (ver >> 17 == 0x7FFF) for (p = SH_VS(ver) ? vs : ps; *p; p++) if (*p == SH_VER(ver)) return 1;
    bad(c, SHE_VERSION, "%08lx is no shader version", ver); return 0;
}
/* which components of a source an instruction looks at */
static int looks(int op, int k, int mask, const SHREG *s, int two)
{
    int want, i, m = 0;
    switch (op) {
    case SH_DP3: case SH_NRM: want = 7; break; case SH_DP4: want = 15; break; case SH_DP2ADD: want = k < 2 ? 3 : 1; break; case SH_CRS: want = 7; break;
    case SH_RCP: case SH_RSQ: case SH_EXP: case SH_LOG: case SH_EXPP: case SH_LOGP: case SH_POW: case SH_SINCOS: want = 1; break;         /* (one component, replicated by its swizzle) */
    case SH_LIT: want = 11; break; case SH_DST: want = k ? 10 : 6; break;
    case SH_M4X4: case SH_M4X3: want = 15; break; case SH_M3X4: case SH_M3X3: case SH_M3X2: want = 7; break;
    case SH_TEX: want = two ? k ? 0 : 3 : 7; break; case SH_TEXCOORD: want = 7; break; case SH_TEXBEM: case SH_TEXBEML: want = 3; break; case SH_BEM: want = 3; break;
    case SH_IFC: case SH_BREAKC: case SH_SETP: want = op == SH_SETP ? mask : 1; break;
    default: want = mask;
    }
    for (i = 0; i < 4; i++) if (want >> i & 1) m |= 1 << s->sw[i];
    return m;
}
static void source(SHCHECK *c, const SHI *o, int k)
{
    const SHREG *s = &o->s[k]; const int v = SH_VER(c->ver), vs = SH_VS(c->ver), use = looks(o->op, k, o->nd ? o->d.mask : 1, s, v >= 0x200), rows = o->op == SH_M4X4 || o->op == SH_M3X4 ? 4 : o->op == SH_M3X2 ? 2 : o->op == SH_M4X3 || o->op == SH_M3X3 ? 3 : 1; const char *n = rx_sh_name(c->ver, o->op);
    switch (s->type) {
    case SR_TEMP:
        if (s->num + (k ? rows - 1 : 0) >= ntemp(c)) { bad(c, SHE_NUMBER, "%s: r%d does not exist", n, s->num); return; }
        if (o->op != SH_SINCOS && o->op != SH_SGN && (c->tmp[s->num] & use) != use) bad(c, SHE_UNSET, "%s reads r%d before it is written", n, s->num);
        break;
    case SR_INPUT:
        if (s->num >= (vs ? 16 : v < 0x300 ? 2 : 10)) { bad(c, SHE_UNDECLARED, "%s: v%d does not exist", n, s->num); return; }
        if ((vs || v >= 0x200) && !c->in[s->num] && !s->rel) bad(c, SHE_UNDECLARED, "%s: v%d was not declared", n, s->num);
        break;
    case SR_CONST: if (!s->rel && s->num + (k ? rows - 1 : 0) >= nconst(c)) bad(c, SHE_NUMBER, "%s: c%d does not exist", n, s->num); if (s->rel && !vs) bad(c, SHE_SRCTYPE, "%s: a constant by an address register", n); break;
    case SR_ADDR:                                /* t# */
        if (vs) { if (v < 0x200 || o->op != SH_MOV) bad(c, SHE_SRCTYPE, "%s: a0 cannot be read", n); break; }
        if (v >= 0x300 || s->num >= (v < 0x104 ? 4 : v == 0x104 ? 6 : 8)) { bad(c, SHE_NUMBER, "%s: t%d does not exist", n, s->num); return; }
        if (v < 0x104) { if (!c->tx[s->num] && !(o->op == SH_TEXBEM || o->op == SH_TEXBEML)) bad(c, SHE_UNSET, "%s reads t%d before it is written", n, s->num); }
        else if (v == 0x104) { if (o->op != SH_TEX && o->op != SH_TEXCOORD) bad(c, SHE_SRCTYPE, "%s: t%d can only be read by texld and texcrd", n, s->num); }
        else if (!c->tx[s->num]) bad(c, SHE_UNDECLARED, "%s: t%d was not declared", n, s->num);
        break;
    case SR_SAMPLER: if ((o->op != SH_TEX && o->op != SH_TEXLDD && o->op != SH_TEXLDL) || k != 1) bad(c, SHE_SRCTYPE, "%s: a sampler here", n); else if (s->num >= 16 || !(c->smp >> s->num & 1)) bad(c, SHE_UNDECLARED, "%s: s%d was not declared", n, s->num); break;
    case SR_CONSTI: if ((o->op != SH_LOOP && o->op != SH_REP) || s->num >= 16) bad(c, SHE_SRCTYPE, "%s: i%d here", n, s->num); break;
    case SR_CONSTB: if ((o->op != SH_IF && o->op != SH_CALLNZ) || s->num >= 16) bad(c, SHE_SRCTYPE, "%s: b%d here", n, s->num); break;
    case SR_LOOP: if (v < 0x200) bad(c, SHE_SRCTYPE, "%s: aL here", n); break;
    case SR_LABEL: if (o->op != SH_CALL && o->op != SH_CALLNZ && o->op != SH_LABEL) bad(c, SHE_SRCTYPE, "%s: a label here", n); break;
    case SR_PRED: if (v < 0x201) bad(c, SHE_SRCTYPE, "%s: p0 here", n); break;
    case SR_MISC: if (vs || v < 0x300) bad(c, SHE_SRCTYPE, "%s: vPos or vFace here", n); break;
    default: bad(c, SHE_SRCTYPE, "%s: a register of kind %d cannot be read", n, s->type);
    }
    /* modifiers: negate; the others belong to pixel shaders 1.x, abs to version 3 */
    if (s->mod > 1) {
        if (v < 0x200 && !vs) { if (s->mod == 13 || (v < 0x104 && (s->mod == 7 || s->mod == 8 || s->mod == 9 || s->mod == 10))) bad(c, SHE_MOD, "%s: source modifier %d", n, s->mod); }
        else if (s->mod == 13) { if (s->type != SR_PRED && s->type != SR_CONSTB) bad(c, SHE_MOD, "%s: 'not' of a number", n); }
        else if (!(v >= 0x300 && (s->mod == 11 || s->mod == 12))) bad(c, SHE_MOD, "%s: source modifier %d", n, s->mod);
    }
}
static void result(SHCHECK *c, const SHI *o)
{
    const SHREG *d = &o->d; const int v = SH_VER(c->ver), vs = SH_VS(c->ver); const char *n = rx_sh_name(c->ver, o->op);
    if (!d->mask) bad(c, SHE_MASK, "%s writes nothing", n);
    if (d->shift && (vs || v >= 0x200)) bad(c, SHE_MOD, "%s: a scaled result", n);
    if ((d->mod & 1) && vs && v < 0x300) bad(c, SHE_MOD, "%s: _sat", n);
    switch (d->type) {
    case SR_TEMP: if (d->num >= ntemp(c)) bad(c, SHE_NUMBER, "%s: r%d does not exist", n, d->num); else c->tmp[d->num] |= d->mask; break;
    case SR_ADDR:
        if (vs) { if (d->num || (v < 0x200 ? o->op != SH_MOV || d->mask != 1 : o->op != SH_MOVA)) bad(c, SHE_DSTTYPE, "%s writes a%d", n, d->num); else c->addr |= d->mask; break; }
        if (d->num >= (v < 0x104 ? 4 : v == 0x104 ? 6 : 8)) { bad(c, SHE_NUMBER, "%s: t%d does not exist", n, d->num); break; }
        if (v >= 0x104 && o->op != SH_TEXKILL) bad(c, SHE_DSTTYPE, "%s writes t%d", n, d->num); else if (v < 0x104) c->tx[d->num] = 15;
        break;
    case SR_RAST: if (!vs || v >= 0x300 || d->num > 2) bad(c, SHE_DSTTYPE, "%s: output %d", n, d->num); else c->out[0][d->num] |= d->mask; break;
    case SR_ATTR: if (!vs || v >= 0x300 || d->num > 1) bad(c, SHE_DSTTYPE, "%s: oD%d", n, d->num); else c->out[1][d->num] |= d->mask; break;
    case SR_TEXOUT: if (!vs || d->num >= (v < 0x300 ? 8 : 12)) bad(c, SHE_DSTTYPE, "%s: oT%d", n, d->num); else c->out[2][d->num] |= d->mask; break;
    case SR_COLOROUT: if (vs || v < 0x200 || d->num > 3) bad(c, SHE_DSTTYPE, "%s: oC%d", n, d->num); else c->out[1][d->num] |= d->mask; break;
    case SR_DEPTHOUT: if (vs || v < 0x200) bad(c, SHE_DSTTYPE, "%s: oDepth", n); else c->out[0][0] |= 1; break;
    case SR_PRED: if (o->op != SH_SETP) bad(c, SHE_DSTTYPE, "%s writes p0", n); break;
    case SR_INPUT: if (!vs && v >= 0x300 && o->op == SH_TEXKILL) { if (d->num > 9 || !c->in[d->num]) bad(c, SHE_UNDECLARED, "%s: v%d was not declared", n, d->num); break; }          /* (texkill has its source where others have their result) */
    default: bad(c, SHE_DSTTYPE, "%s: a register of kind %d cannot be written", n, d->type);
    }
}
static void declared(SHCHECK *c, const SHI *o)
{
    const SHREG *d = &o->d; const int v = SH_VER(c->ver), vs = SH_VS(c->ver);
    if (d->type == SR_INPUT) { if (d->num >= (vs ? 16 : v < 0x300 ? 2 : 10)) bad(c, SHE_DCLREG, "dcl: v%d does not exist", d->num); else c->in[d->num] |= vs ? 15 : d->mask; }
    else if (d->type == SR_SAMPLER) { if (d->num >= (vs ? v < 0x300 ? 0 : 4 : 16)) bad(c, SHE_DCLREG, "dcl: s%d does not exist", d->num); else c->smp |= (WORD)(1 << d->num); }
    else if (d->type == SR_ADDR && !vs) { if (d->num >= 8 || v >= 0x300) bad(c, SHE_DCLREG, "dcl: t%d does not exist", d->num); else c->tx[d->num] |= d->mask; }
    else if (d->type == SR_TEXOUT && vs && v >= 0x300) { if (d->num >= 12) bad(c, SHE_DCLREG, "dcl: o%d does not exist", d->num); if ((o->sem & 31) == 0 && !(o->sem >> 16 & 15)) c->defs[7] |= 1UL << d->num; }
    else if (!(d->type == SR_MISC && !vs && v >= 0x300)) bad(c, SHE_DCLREG, "dcl: a register of kind %d", d->type);
}
void rx_sh_check(SHCHECK *c, const DWORD *t, int n)
{
    SHI o; int k; const int v = SH_VER(c->ver), len = rx_sh_ins(c->ver, t, n, &o);
    if (c->ended) { bad(c, SHE_AFTEREND, "an instruction after the end"); return; }
    if (!len) { if (find(c->ver, (int)(t[0] & 0xFFFF)) && !(t[0] >> 31)) bad(c, SHE_LENGTH, "%s: %d DWORDs", rx_sh_name(c->ver, (int)(t[0] & 0xFFFF)), n); else bad(c, SHE_OP, "instruction %08lx is not in version %d.%d", t[0], v >> 8, v & 255); return; }
    if (len != n) { bad(c, SHE_LENGTH, "%s: %d DWORDs instead of %d", o.op == SH_END ? "end" : o.op == SH_COMMENT ? "a comment" : rx_sh_name(c->ver, o.op), n, len); return; }
    switch (o.op) {
    case SH_END: c->ended = 1; return; case SH_COMMENT: case SH_NOP: return;
    case SH_PHASE: if (c->phase++) bad(c, SHE_FLOW, "a second phase"); c->count = c->tex = 0; for (k = 0; k < 32; k++) c->tmp[k] &= 7; return;         /* (alpha is lost there) */
    case SH_DCL: declared(c, &o); return;
    case SH_DEF: if (o.d.type != SR_CONST || o.d.num >= nconst(c)) bad(c, SHE_NUMBER, "def: c%d does not exist", o.d.num); return;
    case SH_DEFI: if (o.d.type != SR_CONSTI || o.d.num >= 16) bad(c, SHE_NUMBER, "defi: i%d does not exist", o.d.num); return;
    case SH_DEFB: if (o.d.type != SR_CONSTB || o.d.num >= 16) bad(c, SHE_NUMBER, "defb: b%d does not exist", o.d.num); return;
    case SH_IF: case SH_IFC: case SH_LOOP: case SH_REP: c->depth++; break;
    case SH_ENDIF: case SH_ENDLOOP: case SH_ENDREP: if (--c->depth < 0) { c->depth = 0; bad(c, SHE_FLOW, "%s without a beginning", rx_sh_name(c->ver, o.op)); } break;
    default: break;
    }
    for (k = 0; k < o.ns; k++) if (!(o.op == SH_SGN && o.s[k].type == 0 && k && len < 5)) source(c, &o, k);
    if (o.op == SH_TEXKILL && v < 0x104) c->tx[o.d.num & 7] = 15; else if (o.nd && !(o.op == SH_TEXKILL && o.d.type == SR_TEMP)) result(c, &o);
    if (o.op >= SH_TEXCOORD && o.op <= SH_TEXM3X3VSPEC) c->tex++; else c->count++;
}
void rx_sh_finish(SHCHECK *c)
{
    const int v = SH_VER(c->ver);
    if (!c->ended) bad(c, SHE_NOEND, "no end mark");
    if (c->depth) bad(c, SHE_FLOW, "%d blocks are not closed", c->depth);
    if (SH_VS(c->ver)) {
        if (v < 0x300 ? (c->out[0][0] & 15) != 15 && !(v < 0x200 && c->out[0][0]) : !c->defs[7]) bad(c, SHE_NOPOS, "no position is written");
        if (v < 0x200 && c->count > 128) bad(c, SHE_COUNT, "%d instructions, 128 are allowed", c->count);
        else if (v == 0x200 && c->count > 256) bad(c, SHE_COUNT, "%d instructions, 256 are allowed", c->count);
    } else {
        /* (a pixel shader without a colour passes on Windows, too: Wine's test of the validator) */
        if (v < 0x104 ? c->tex > 4 || c->count > 8 + 8 : v == 0x104 ? c->tex > 6 || c->count > 16 : v == 0x200 && (c->tex > 32 || c->count > 64)) bad(c, SHE_COUNT, "%d texture and %d arithmetic instructions", c->tex, c->count);
    }
}

/* ---- IDirect3DShaderValidator9 ------------------------------------------------------- */
/* Behaviour as Wine's tests measured it on Windows: a mistake in the shader
 * is told through the callback and makes End fail; one in the use of the
 * interface makes the call fail and every later one, too. */
typedef HRESULT (WINAPI *VALCB)(const char *file, int line, DWORD zero, DWORD id, const char *text, void *context);
typedef struct { const void *vt; long ref; int state; VALCB cb; void *ctx; const char *file; int line; SHCHECK c; } VALID;       /* state: 0 free, 1 begun, 2 has a version, 3 broken */
static void tell(void *who, int id, const char *text) { VALID *v = (VALID *)who; if (v->cb) v->cb(v->file, v->line, 0, (DWORD)id, text, v->ctx); }
static HRESULT misuse(VALID *v, int id, int line, const char *text) { v->file = NULL; v->line = line; tell(v, id, text); return E_FAIL; }
static HRESULT WINAPI va_QI(VALID *v, REFIID r, void **o) { (void)v; (void)r; if (!o) return E_POINTER; *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI va_AddRef(VALID *v) { return (ULONG)InterlockedIncrement(&v->ref); }
static ULONG WINAPI va_Release(VALID *v) { long n = InterlockedDecrement(&v->ref); if (!n) rx_free(v); return (ULONG)n; }
static HRESULT WINAPI va_Begin(VALID *v, VALCB cb, void *ctx, DWORD x)
{
    (void)x; if (v->state) { if (cb) { v->cb = cb; v->ctx = ctx; } return misuse(v, SHE_BEGIN, 0, "IDirect3DShaderValidator9::Begin called before the last shader was ended"); }
    v->cb = cb; v->ctx = ctx; v->state = 1; return S_OK;
}
static HRESULT WINAPI va_Instruction(VALID *v, const char *file, int line, const DWORD *t, UINT n)
{
    if (v->state == 3) return E_FAIL;
    if (!v->state || !t || !n) { v->state = 3; return misuse(v, SHE_FAILED, 0, v->state ? "IDirect3DShaderValidator9::Instruction without an instruction" : "IDirect3DShaderValidator9::Instruction called before Begin"); }
    v->file = file; v->line = line;
    if (v->state == 1) {
        if (n == 1 && t[0] >> 17 == 0x7FFF) { rx_sh_begin(&v->c, t[0], tell, v); v->state = 2; return S_OK; }
        misuse(v, SHE_NOVERSION, -1, "the first token of a shader has to be its version"); v->state = 3;
        return misuse(v, SHE_FAILED, 0, "IDirect3DShaderValidator9::Instruction failed; the validator cannot be used any more");
    }
    rx_sh_check(&v->c, t, (int)n); return S_OK;
}
static HRESULT WINAPI va_End(VALID *v)
{
    if (v->state != 2) return E_FAIL;
    v->file = NULL; v->line = 0; rx_sh_finish(&v->c); v->state = 0; return v->c.errors ? E_FAIL : S_OK;
}
static const void *const g_vavt[] = { (const void *)va_QI, (const void *)va_AddRef, (const void *)va_Release, (const void *)va_Begin, (const void *)va_Instruction, (const void *)va_End };
void * WINAPI rxe_Direct3DShaderValidatorCreate9(void)
{
    VALID *v = (VALID *)rx_alloc(sizeof *v); if (v) { v->vt = g_vavt; v->ref = 1; } return v;
}

/* ---- the objects ------------------------------------------------------------------------ */
static void say(void *who, int id, const char *text) { char b[300]; wsprintfA(b, "a %s shader was refused: %.200s (%d)", (const char *)who, text, id); rx_once(b); }
HRESULT rx_sh_new(RXDEV *d, int ps, const DWORD *fn, const void *vt, RXSH **o)
{
    RXSH *s; int n = 0;
    *o = NULL;
    if (fn) {
        SHCHECK c; SHI i; int l;
        if (!rx_sh_begin(&c, fn[0], say, ps ? "pixel" : "vertex") || (ps != 0) == (SH_VS(fn[0]) != 0)) return D3DERR_INVALIDCALL;
        if (d->ver < 9 && !ps) memset(c.in, 15, sizeof c.in);                /* (version 8 declares its inputs outside of the program) */
        for (n = 1; ; n += l) { l = rx_sh_ins(fn[0], fn + n, 0x4000, &i); rx_sh_check(&c, fn + n, l ? l : 1); if (!l || c.errors) return D3DERR_INVALIDCALL; if (i.op == SH_END) break; }
        n++; rx_sh_finish(&c); if (c.errors) return D3DERR_INVALIDCALL;
    }
    s = (RXSH *)rx_obj(sizeof *s, ps ? RXO_PS : RXO_VS, d, vt); if (!s) return E_OUTOFMEMORY;
    if (fn) {
        s->fn = (DWORD *)rx_alloc((DWORD)n * 4); if (s->fn) { memcpy(s->fn, fn, n * 4); s->nfn = n; if (SH_VER(fn[0]) >= (DWORD)(ps ? 0x200 : 0x300)) s->sm = rx_sm_make(fn, n); else s->prog = ps ? rx_ps_make(fn, n) : rx_vs_make(fn, n, d->ver >= 9); }
        if (!s->prog && !s->sm) { rx_release(s); return E_OUTOFMEMORY; }
    }
    s->ps = ps; s->handle = (++d->nsh << 1) | 1; s->next = d->sh; d->sh = s; *o = s;
    return D3D_OK;
}
RXSH *rx_sh_find(RXDEV *d, int ps, DWORD h) { RXSH *s; for (s = d->sh; s; s = s->next) if (s->handle == h && s->ps == ps) return s; return NULL; }
void rx_sh_free(RXSH *s)
{
    RXDEV *d = s->o.dev; RXSH **pp;
    for (pp = &d->sh; *pp; pp = &(*pp)->next) if (*pp == s) { *pp = s->next; break; }
    if (s->decl) rx_release(s->decl);
    if (s->ps) rx_free(s->prog); else rx_vs_free(s->prog);
    rx_sm_free(s->sm);
    rx_free(s->dtok); rx_free(s->fn);
}
