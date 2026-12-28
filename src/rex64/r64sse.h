/*
 * RetroExtender - REX64: SSE, SSE2, SSE3, SSSE3, SSE4.1 and SSE4.2 for the
 * interpreter, without any SSE instruction of the host.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * Arithmetic is done by the x87 unit with its precision set to 53 bits:
 * right for double; float results are rounded once more to 24 bits, which
 * is exact because 53 >= 2 * 24 + 2.  (Double results that are denormal can
 * be off by one unit in the last place.)
 */
static void set_round(CPU *c)
{
    c->xprec = 0x027F | ((c->mxcsr >> 13) & 3) << 10;
    __asm__ __volatile__("fnclex; fldcw %0" : : "m"(c->xprec));
}
typedef union { u32 u; volatile float f; } FL;
typedef union { u64 u; volatile double d; } DB;
#define FNAN(x) (((x) & 0x7fffffffu) > 0x7f800000u)
#define DNAN(x) (((x) & 0x7fffffffffffffffull) > 0x7ff0000000000000ull)
enum { O_ADD, O_MUL, O_SUB, O_MIN, O_DIV, O_MAX, O_SQRT };
static inline double fsqrt_(double d) { __asm__("fsqrt" : "+t"(d)); return d; }
static u32 f32op(int op, u32 a, u32 b)
{
    FL x, y; x.u = a; y.u = b;
    if (op == O_MIN) return FNAN(a) || FNAN(b) ? b : x.f < y.f ? a : b;
    if (op == O_MAX) return FNAN(a) || FNAN(b) ? b : x.f > y.f ? a : b;
    if (op != O_SQRT && FNAN(a)) return a | 0x400000;
    if (FNAN(b)) return b | 0x400000;
    switch (op) { case O_ADD: x.f = (float)((double)x.f + y.f); break; case O_MUL: x.f = (float)((double)x.f * y.f); break; case O_SUB: x.f = (float)((double)x.f - y.f); break;
        case O_DIV: x.f = (float)((double)x.f / y.f); break; default: x.f = (float)fsqrt_(y.f); }
    return x.u;
}
static u64 f64op(int op, u64 a, u64 b)
{
    DB x, y; x.u = a; y.u = b;
    if (op == O_MIN) return DNAN(a) || DNAN(b) ? b : x.d < y.d ? a : b;
    if (op == O_MAX) return DNAN(a) || DNAN(b) ? b : x.d > y.d ? a : b;
    if (op != O_SQRT && DNAN(a)) return a | 0x8000000000000ull;
    if (DNAN(b)) return b | 0x8000000000000ull;
    switch (op) { case O_ADD: x.d = x.d + y.d; break; case O_MUL: x.d = x.d * y.d; break; case O_SUB: x.d = x.d - y.d; break;
        case O_DIV: x.d = x.d / y.d; break; default: x.d = fsqrt_(y.d); }
    return x.u;
}
/* to an integer: trunc or by the rounding mode; out of range gives the "indefinite" value as SSE does */
static u64 toint(CPU *c, double d, int wide, int trunc)
{
    u32 cw = trunc ? c->xprec | 0xC00 : c->xprec; volatile s64 q; volatile s32 l;
    if (wide) { __asm__ __volatile__("fldcw %1\n\tfistpll %0" : "=m"(q) : "m"(cw), "t"(d) : "st"); }
    else { __asm__ __volatile__("fldcw %1\n\tfistpl %0" : "=m"(l) : "m"(cw), "t"(d) : "st"); q = (u32)l; }
    __asm__ __volatile__("fnclex\n\tfldcw %0" : : "m"(c->xprec));
    return (u64)q;
}
static double rnd(CPU *c, double d, int imm)
{
    u32 cw = imm & 4 ? c->xprec : (c->xprec & ~0xC00u) | (imm & 3) << 10; double r;
    __asm__ __volatile__("fldcw %1\n\tfrndint\n\tfldcw %3" : "=t"(r) : "m"(cw), "0"(d), "m"(c->xprec)); return r;
}
static inline float f_of(u32 u) { FL x; x.u = u; return x.f; }
static inline double d_of(u64 u) { DB x; x.u = u; return x.d; }
static inline u32 u_of(double d) { FL x; x.f = (float)d; return x.u; }
static inline u64 q_of(double d) { DB x; x.d = d; return x.u; }
static u64 f2d(u32 u) { if (FNAN(u)) return (u64)(u & 0x80000000u) << 32 | 0x7ff8000000000000ull | (u64)(u & 0x7fffff) << 29; return q_of(f_of(u)); }
static u32 d2f(u64 u) { if (DNAN(u)) return (u32)(u >> 32 & 0x80000000u) | 0x7fc00000u | ((u32)(u >> 29) & 0x7fffff); return u_of(d_of(u)); }
static int cmp_bits(int lt, int eq, int un, int p)               /* CMPPS predicates */
{
    int r; switch (p & 3) { case 0: r = eq; break; case 1: r = lt; break; case 2: r = lt || eq; break; default: r = un; }
    return p & 4 ? !r : r;
}
static u32 f32cmp(u32 a, u32 b, int p) { int un = FNAN(a) || FNAN(b); float x = f_of(a), y = f_of(b); return cmp_bits(!un && x < y, !un && x == y, un, p) ? ~0u : 0; }
static u64 f64cmp(u64 a, u64 b, int p) { int un = DNAN(a) || DNAN(b); double x = d_of(a), y = d_of(b); return cmp_bits(!un && x < y, !un && x == y, un, p) ? ~0ull : 0; }

static void fx_save(CPU *c, u8 *d)
{
    int i, j; u32 tag = 0;
    for (i = 0; i < 512; i++) if (i < 416) d[i] = 0;
    for (i = 0; i < 8; i++) if (((c->fpu[2] >> (2 * i)) & 3) != 3) tag |= 1u << i;
    *(u16*)d = (u16)c->fpu[0]; *(u16*)(d + 2) = (u16)c->fpu[1]; d[4] = (u8)tag; *(u32*)(d + 24) = c->mxcsr; *(u32*)(d + 28) = 0xFFFF;
    for (i = 0; i < 8; i++) for (j = 0; j < 10; j++) d[32 + 16 * i + j] = ((u8*)(c->fpu + 7))[10 * i + j];
    for (i = 0; i < 16; i++) { ((u64*)(d + 160))[2 * i] = c->x[i].q[0]; ((u64*)(d + 160))[2 * i + 1] = c->x[i].q[1]; }
}
static void fx_restore(CPU *c, u8 *d)
{
    int i, j, top = (*(u16*)(d + 2) >> 11) & 7; u32 tag = 0;
    if (*(u32*)(d + 24) & 0xffff0000u) fault(c, 0xC0000005u, 0, ~0ull);
    for (i = 0; i < 8; i++) {                                    /* the full tags are worked out from the values */
        u32 t = 3;
        if (d[4] >> i & 1) { u8 *r = d + 32 + 16 * ((i - top) & 7); u32 e = *(u16*)(r + 8) & 0x7fff; u64 m = *(u64*)r; t = e == 0x7fff ? 2 : e == 0 ? (m ? 2 : 1) : (s64)m < 0 ? 0 : 2; }
        tag |= t << (2 * i);
    }
    c->fpu[0] = 0xFFFF0000 | *(u16*)d; c->fpu[1] = 0xFFFF0000 | *(u16*)(d + 2); c->fpu[2] = 0xFFFF0000 | tag; c->fpu[3] = c->fpu[4] = c->fpu[5] = c->fpu[6] = 0;
    for (i = 0; i < 8; i++) for (j = 0; j < 10; j++) ((u8*)(c->fpu + 7))[10 * i + j] = d[32 + 16 * i + j];
    c->mxcsr = *(u32*)(d + 24);
    for (i = 0; i < 16; i++) { c->x[i].q[0] = ((u64*)(d + 160))[2 * i]; c->x[i].q[1] = ((u64*)(d + 160))[2 * i + 1]; }
    set_round(c);
}

static const XMM *src(CPU *c, XMM *t)                            /* 128 bits */
{
    u8 *p;
    if (c->mod == 3) { *t = c->x[c->rm]; return t; }
    p = H(c, c->ea, 0); t->q[0] = *(volatile u64*)p; t->q[1] = *(volatile u64*)(p + 8); return t;
}
static void store16(CPU *c, const XMM *v)
{
    if (c->mod == 3) c->x[c->rm] = *v;
    else { u8 *p = H(c, c->ea, 1); ((volatile u32*)p)[3] = v->d[3]; ((volatile u32*)p)[0] = v->d[0]; ((volatile u32*)p)[1] = v->d[1]; ((volatile u32*)p)[2] = v->d[2]; }
}
static inline u64 src64(CPU *c) { return c->mod == 3 ? c->x[c->rm].q[0] : rd64(c, c->ea); }
static inline u32 src32(CPU *c) { return c->mod == 3 ? c->x[c->rm].d[0] : rd32(c, c->ea); }
static inline int ss8(int v) { return v > 127 ? 127 : v < -128 ? -128 : v; }
static inline int us8(int v) { return v > 255 ? 255 : v < 0 ? 0 : v; }
static inline int ss16(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
static inline int us16(int v) { return v > 65535 ? 65535 : v < 0 ? 0 : v; }

/* the integer instructions 66 0F 60 ... FE of the form xmm, xmm/m128; 0: not one of them */
static int pint(int op, XMM *d, const XMM *s)
{
    XMM a = *d, r; int i;
#define EACH(n, e) for (i = 0; i < n; i++) { e; } break
    switch (op) {
    case 0x60: EACH(8, r.b[2 * i] = a.b[i]; r.b[2 * i + 1] = s->b[i]);
    case 0x61: EACH(4, r.w[2 * i] = a.w[i]; r.w[2 * i + 1] = s->w[i]);
    case 0x62: r.d[0] = a.d[0]; r.d[1] = s->d[0]; r.d[2] = a.d[1]; r.d[3] = s->d[1]; break;
    case 0x6C: r.q[0] = a.q[0]; r.q[1] = s->q[0]; break;
    case 0x68: EACH(8, r.b[2 * i] = a.b[8 + i]; r.b[2 * i + 1] = s->b[8 + i]);
    case 0x69: EACH(4, r.w[2 * i] = a.w[4 + i]; r.w[2 * i + 1] = s->w[4 + i]);
    case 0x6A: r.d[0] = a.d[2]; r.d[1] = s->d[2]; r.d[2] = a.d[3]; r.d[3] = s->d[3]; break;
    case 0x6D: r.q[0] = a.q[1]; r.q[1] = s->q[1]; break;
    case 0x63: EACH(8, r.b[i] = ss8(a.sw[i]); r.b[8 + i] = ss8(s->sw[i]));
    case 0x67: EACH(8, r.b[i] = us8(a.sw[i]); r.b[8 + i] = us8(s->sw[i]));
    case 0x6B: EACH(4, r.w[i] = ss16(a.sd[i]); r.w[4 + i] = ss16(s->sd[i]));
    case 0x64: EACH(16, r.b[i] = a.sb[i] > s->sb[i] ? 255 : 0);
    case 0x65: EACH(8, r.w[i] = a.sw[i] > s->sw[i] ? 0xffff : 0);
    case 0x66: EACH(4, r.d[i] = a.sd[i] > s->sd[i] ? ~0u : 0);
    case 0x74: EACH(16, r.b[i] = a.b[i] == s->b[i] ? 255 : 0);
    case 0x75: EACH(8, r.w[i] = a.w[i] == s->w[i] ? 0xffff : 0);
    case 0x76: EACH(4, r.d[i] = a.d[i] == s->d[i] ? ~0u : 0);
    case 0xD1: EACH(8, r.w[i] = s->q[0] > 15 ? 0 : a.w[i] >> s->d[0]);
    case 0xD2: EACH(4, r.d[i] = s->q[0] > 31 ? 0 : a.d[i] >> s->d[0]);
    case 0xD3: EACH(2, r.q[i] = s->q[0] > 63 ? 0 : a.q[i] >> s->d[0]);
    case 0xE1: EACH(8, r.w[i] = a.sw[i] >> (s->q[0] > 15 ? 15 : s->d[0]));
    case 0xE2: EACH(4, r.d[i] = a.sd[i] >> (s->q[0] > 31 ? 31 : s->d[0]));
    case 0xF1: EACH(8, r.w[i] = s->q[0] > 15 ? 0 : a.w[i] << s->d[0]);
    case 0xF2: EACH(4, r.d[i] = s->q[0] > 31 ? 0 : a.d[i] << s->d[0]);
    case 0xF3: EACH(2, r.q[i] = s->q[0] > 63 ? 0 : a.q[i] << s->d[0]);
    case 0xD4: EACH(2, r.q[i] = a.q[i] + s->q[i]);
    case 0xFB: EACH(2, r.q[i] = a.q[i] - s->q[i]);
    case 0xFC: EACH(16, r.b[i] = a.b[i] + s->b[i]);
    case 0xFD: EACH(8, r.w[i] = a.w[i] + s->w[i]);
    case 0xFE: EACH(4, r.d[i] = a.d[i] + s->d[i]);
    case 0xF8: EACH(16, r.b[i] = a.b[i] - s->b[i]);
    case 0xF9: EACH(8, r.w[i] = a.w[i] - s->w[i]);
    case 0xFA: EACH(4, r.d[i] = a.d[i] - s->d[i]);
    case 0xD8: EACH(16, r.b[i] = us8(a.b[i] - s->b[i]));
    case 0xD9: EACH(8, r.w[i] = us16(a.w[i] - s->w[i]));
    case 0xDC: EACH(16, r.b[i] = us8(a.b[i] + s->b[i]));
    case 0xDD: EACH(8, r.w[i] = us16(a.w[i] + s->w[i]));
    case 0xE8: EACH(16, r.b[i] = ss8(a.sb[i] - s->sb[i]));
    case 0xE9: EACH(8, r.w[i] = ss16(a.sw[i] - s->sw[i]));
    case 0xEC: EACH(16, r.b[i] = ss8(a.sb[i] + s->sb[i]));
    case 0xED: EACH(8, r.w[i] = ss16(a.sw[i] + s->sw[i]));
    case 0xDA: EACH(16, r.b[i] = a.b[i] < s->b[i] ? a.b[i] : s->b[i]);
    case 0xDE: EACH(16, r.b[i] = a.b[i] > s->b[i] ? a.b[i] : s->b[i]);
    case 0xEA: EACH(8, r.w[i] = a.sw[i] < s->sw[i] ? a.w[i] : s->w[i]);
    case 0xEE: EACH(8, r.w[i] = a.sw[i] > s->sw[i] ? a.w[i] : s->w[i]);
    case 0xDB: r.q[0] = a.q[0] & s->q[0]; r.q[1] = a.q[1] & s->q[1]; break;
    case 0xDF: r.q[0] = ~a.q[0] & s->q[0]; r.q[1] = ~a.q[1] & s->q[1]; break;
    case 0xEB: r.q[0] = a.q[0] | s->q[0]; r.q[1] = a.q[1] | s->q[1]; break;
    case 0xEF: r.q[0] = a.q[0] ^ s->q[0]; r.q[1] = a.q[1] ^ s->q[1]; break;
    case 0xD5: EACH(8, r.w[i] = (u16)((u32)a.w[i] * s->w[i]));
    case 0xE4: EACH(8, r.w[i] = (u16)((u32)a.w[i] * s->w[i] >> 16));
    case 0xE5: EACH(8, r.w[i] = (u16)((s32)a.sw[i] * s->sw[i] >> 16));
    case 0xF4: EACH(2, r.q[i] = (u64)a.d[2 * i] * s->d[2 * i]);
    case 0xF5: EACH(4, r.d[i] = (u32)((s32)a.sw[2 * i] * s->sw[2 * i]) + (u32)((s32)a.sw[2 * i + 1] * s->sw[2 * i + 1]));
    case 0xF6: { int k; r.q[0] = r.q[1] = 0; for (k = 0; k < 2; k++) for (i = 0; i < 8; i++) { int t = a.b[8 * k + i] - s->b[8 * k + i]; r.d[2 * k] += t < 0 ? -t : t; } break; }
    case 0xE0: EACH(16, r.b[i] = (a.b[i] + s->b[i] + 1) >> 1);
    case 0xE3: EACH(8, r.w[i] = (a.w[i] + s->w[i] + 1) >> 1);
    default: return 0;
    }
    *d = r; return 1;
}
static u32 crc32c(u32 crc, u64 v, int bytes)
{
    int i; for (i = 0; i < bytes * 8; i++) { u32 b = (crc ^ (u32)(v >> i)) & 1; crc = crc >> 1 ^ (b ? 0x82F63B78u : 0); } return crc;
}
static const u8 *op38(CPU *c, const u8 *p)
{
    int op = *p++, i, sz; XMM t, r, a, *d; const XMM *s;
    if (op >= 0xF0) {
        if (op > 0xF1) fault(c, 0xC000001Du, 0, 0);
        sz = c->rex & 8 ? 3 : c->o16 ? 1 : 2; p = modrm(c, p, 0);
        if (c->rep == 0xF2) { int ss = op == 0xF0 ? 0 : sz; u64 v = rd_rm(c, ss); c->r[c->reg] = crc32c((u32)c->r[c->reg], v, 1 << ss); return p; }
        if (c->mod == 3) fault(c, 0xC000001Du, 0, 0);
        if (op == 0xF0) { u64 v = rdm(c, c->ea, sz); wrr(c, c->reg, sz, sz == 3 ? __builtin_bswap64(v) : sz == 2 ? __builtin_bswap32((u32)v) : (u16)((u16)v >> 8 | (u16)v << 8)); }
        else { u64 v = rdr(c, c->reg, sz); wrm(c, c->ea, sz, sz == 3 ? __builtin_bswap64(v) : sz == 2 ? __builtin_bswap32((u32)v) : (u16)((u16)v >> 8 | (u16)v << 8)); }
        return p;
    }
    if (!c->o16) fault(c, 0xC000001Du, 0, 0);
    p = modrm(c, p, 0); d = &c->x[c->reg]; a = *d;
    if ((op >= 0x20 && op <= 0x25) || (op >= 0x30 && op <= 0x35)) {
        int sg = op < 0x30; static const u8 n[6] = { 8, 4, 2, 8, 4, 8 };
        if (c->mod == 3) t = c->x[c->rm]; else { t.q[1] = 0; t.q[0] = n[op & 7] == 8 ? rd64(c, c->ea) : rdm(c, c->ea, n[op & 7] == 4 ? 2 : 1); }
        switch (op & 7) {
        case 0: for (i = 0; i < 8; i++) r.w[i] = sg ? (u16)(s16)t.sb[i] : t.b[i]; break;
        case 1: for (i = 0; i < 4; i++) r.d[i] = sg ? (u32)(s32)t.sb[i] : t.b[i]; break;
        case 2: for (i = 0; i < 2; i++) r.q[i] = sg ? (u64)(s64)t.sb[i] : t.b[i]; break;
        case 3: for (i = 0; i < 4; i++) r.d[i] = sg ? (u32)(s32)t.sw[i] : t.w[i]; break;
        case 4: for (i = 0; i < 2; i++) r.q[i] = sg ? (u64)(s64)t.sw[i] : t.w[i]; break;
        default: for (i = 0; i < 2; i++) r.q[i] = sg ? (u64)(s64)t.sd[i] : t.d[i]; break;
        }
        *d = r; return p;
    }
    s = src(c, &t);
    switch (op) {
    case 0x00: EACH(16, r.b[i] = s->b[i] & 0x80 ? 0 : a.b[s->b[i] & 15]);
    case 0x01: EACH(4, r.w[i] = a.w[2 * i] + a.w[2 * i + 1]; r.w[4 + i] = s->w[2 * i] + s->w[2 * i + 1]);
    case 0x02: EACH(2, r.d[i] = a.d[2 * i] + a.d[2 * i + 1]; r.d[2 + i] = s->d[2 * i] + s->d[2 * i + 1]);
    case 0x03: EACH(4, r.w[i] = ss16(a.sw[2 * i] + a.sw[2 * i + 1]); r.w[4 + i] = ss16(s->sw[2 * i] + s->sw[2 * i + 1]));
    case 0x04: EACH(8, r.w[i] = ss16(a.b[2 * i] * s->sb[2 * i] + a.b[2 * i + 1] * s->sb[2 * i + 1]));
    case 0x05: EACH(4, r.w[i] = a.w[2 * i] - a.w[2 * i + 1]; r.w[4 + i] = s->w[2 * i] - s->w[2 * i + 1]);
    case 0x06: EACH(2, r.d[i] = a.d[2 * i] - a.d[2 * i + 1]; r.d[2 + i] = s->d[2 * i] - s->d[2 * i + 1]);
    case 0x07: EACH(4, r.w[i] = ss16(a.sw[2 * i] - a.sw[2 * i + 1]); r.w[4 + i] = ss16(s->sw[2 * i] - s->sw[2 * i + 1]));
    case 0x08: EACH(16, r.b[i] = s->sb[i] < 0 ? -a.b[i] : s->sb[i] ? a.b[i] : 0);
    case 0x09: EACH(8, r.w[i] = s->sw[i] < 0 ? -a.w[i] : s->sw[i] ? a.w[i] : 0);
    case 0x0A: EACH(4, r.d[i] = s->sd[i] < 0 ? -a.d[i] : s->sd[i] ? a.d[i] : 0);
    case 0x0B: EACH(8, r.w[i] = (u16)((((s32)a.sw[i] * s->sw[i] >> 14) + 1) >> 1));
    case 0x10: EACH(16, r.b[i] = c->x[0].b[i] & 0x80 ? s->b[i] : a.b[i]);
    case 0x14: EACH(4, r.d[i] = c->x[0].sd[i] < 0 ? s->d[i] : a.d[i]);
    case 0x15: EACH(2, r.q[i] = c->x[0].sq[i] < 0 ? s->q[i] : a.q[i]);
    case 0x17: { int z = !((a.q[0] & s->q[0]) | (a.q[1] & s->q[1])), cf = !((~a.q[0] & s->q[0]) | (~a.q[1] & s->q[1])); setf(c, (z ? F_Z : 0) | (cf ? F_C : 0)); return p; }
    case 0x1C: EACH(16, r.b[i] = s->sb[i] < 0 ? -s->b[i] : s->b[i]);
    case 0x1D: EACH(8, r.w[i] = s->sw[i] < 0 ? -s->w[i] : s->w[i]);
    case 0x1E: EACH(4, r.d[i] = s->sd[i] < 0 ? -s->d[i] : s->d[i]);
    case 0x28: EACH(2, r.q[i] = (u64)((s64)a.sd[2 * i] * s->sd[2 * i]));
    case 0x29: EACH(2, r.q[i] = a.q[i] == s->q[i] ? ~0ull : 0);
    case 0x2A: r = *s; break;
    case 0x2B: EACH(4, r.w[i] = us16(a.sd[i]); r.w[4 + i] = us16(s->sd[i]));
    case 0x37: EACH(2, r.q[i] = a.sq[i] > s->sq[i] ? ~0ull : 0);
    case 0x38: EACH(16, r.b[i] = a.sb[i] < s->sb[i] ? a.b[i] : s->b[i]);
    case 0x39: EACH(4, r.d[i] = a.sd[i] < s->sd[i] ? a.d[i] : s->d[i]);
    case 0x3A: EACH(8, r.w[i] = a.w[i] < s->w[i] ? a.w[i] : s->w[i]);
    case 0x3B: EACH(4, r.d[i] = a.d[i] < s->d[i] ? a.d[i] : s->d[i]);
    case 0x3C: EACH(16, r.b[i] = a.sb[i] > s->sb[i] ? a.b[i] : s->b[i]);
    case 0x3D: EACH(4, r.d[i] = a.sd[i] > s->sd[i] ? a.d[i] : s->d[i]);
    case 0x3E: EACH(8, r.w[i] = a.w[i] > s->w[i] ? a.w[i] : s->w[i]);
    case 0x3F: EACH(4, r.d[i] = a.d[i] > s->d[i] ? a.d[i] : s->d[i]);
    case 0x40: EACH(4, r.d[i] = a.d[i] * s->d[i]);
    case 0x41: { int m = 0; for (i = 1; i < 8; i++) if (s->w[i] < s->w[m]) m = i; r.q[0] = r.q[1] = 0; r.w[0] = s->w[m]; r.w[1] = m; break; }
    default: fault(c, 0xC000001Du, 0, 0);
    }
    *d = r; return p;
}
/* PCMPESTRM / ESTRI / ISTRM / ISTRI */
static void pcmpstr(CPU *c, int op, const XMM *a, const XMM *b, int imm)
{
    int wide = imm & 1, sg = imm & 2, n = wide ? 8 : 16, la, lb, i, j, r1 = 0, r2; 
#define EL(x, i) (wide ? (sg ? x->sw[i] : x->w[i]) : (sg ? x->sb[i] : x->b[i]))
    if (op < 0x62) { s64 x = c->rex & 8 ? (s64)c->r[RAX] : (s32)c->r[RAX], y = c->rex & 8 ? (s64)c->r[RDX] : (s32)c->r[RDX]; if (x < 0) x = -x; if (y < 0) y = -y; la = x > n || x < 0 ? n : (int)x; lb = y > n || y < 0 ? n : (int)y; }
    else { for (la = 0; la < n && EL(a, la); la++) ; for (lb = 0; lb < n && EL(b, lb); lb++) ; }
    switch ((imm >> 2) & 3) {
    case 0: for (j = 0; j < lb; j++) for (i = 0; i < la; i++) if (EL(a, i) == EL(b, j)) r1 |= 1 << j; break;
    case 1: for (j = 0; j < lb; j++) for (i = 0; i + 1 < la; i += 2) if (EL(b, j) >= EL(a, i) && EL(b, j) <= EL(a, i + 1)) r1 |= 1 << j; break;
    case 2: for (j = 0; j < n; j++) if (j < la && j < lb ? EL(a, j) == EL(b, j) : j >= la && j >= lb) r1 |= 1 << j; break;
    default: for (j = 0; j < n; j++) { int ok = 1; for (i = 0; i < la && i + j < n; i++) if (i + j >= lb || EL(a, i) != EL(b, i + j)) { ok = 0; break; } if (ok) r1 |= 1 << j; } break;
    }
    r2 = r1; if (imm & 0x10) r2 ^= imm & 0x20 ? (1 << lb) - 1 : (1 << n) - 1;
    if (op & 1) c->r[RCX] = !r2 ? n : imm & 0x40 ? 31 - __builtin_clz(r2) : __builtin_ctz(r2);
    else { XMM r; r.q[0] = r.q[1] = 0; if (!(imm & 0x40)) r.d[0] = r2; else for (i = 0; i < n; i++) if (r2 >> i & 1) { if (wide) r.w[i] = 0xffff; else r.b[i] = 0xff; } c->x[0] = r; }
    setf(c, (r2 ? F_C : 0) | (lb < n ? F_Z : 0) | (la < n ? F_S : 0) | (r2 & 1 ? F_O : 0));
}
static const u8 *op3a(CPU *c, const u8 *p)
{
    int op = *p++, i, imm; XMM t, r, a, *d; const XMM *s;
    if (!c->o16) fault(c, 0xC000001Du, 0, 0);
    p = modrm(c, p, 1); d = &c->x[c->reg]; a = r = *d;
    switch (op) {                                                /* those with a general register or a small operand */
    case 0x0A: { u32 v = src32(c); imm = *p++; d->d[0] = FNAN(v) ? v | 0x400000 : u_of(rnd(c, f_of(v), imm)); return p; }
    case 0x0B: { u64 v = src64(c); imm = *p++; d->q[0] = DNAN(v) ? v | 0x8000000000000ull : q_of(rnd(c, d_of(v), imm)); return p; }
    case 0x14: imm = *p++ & 15; if (c->mod == 3) c->r[c->rm] = a.b[imm]; else wrm(c, c->ea, 0, a.b[imm]); return p;
    case 0x15: imm = *p++ & 7; if (c->mod == 3) c->r[c->rm] = a.w[imm]; else wrm(c, c->ea, 1, a.w[imm]); return p;
    case 0x16: imm = *p++; if (c->rex & 8) wr_rm(c, 3, a.q[imm & 1]); else wr_rm(c, 2, a.d[imm & 3]); return p;
    case 0x17: imm = *p++; wr_rm(c, 2, a.d[imm & 3]); return p;
    case 0x20: { u32 v = c->mod == 3 ? (u8)c->r[c->rm] : (u32)rdm(c, c->ea, 0); d->b[*p++ & 15] = v; return p; }
    case 0x21: { u32 v; imm = c->mod == 3 ? 0 : 0; v = c->mod == 3 ? c->x[c->rm].d[*p >> 6] : rd32(c, c->ea); imm = *p++; r.d[(imm >> 4) & 3] = v; for (i = 0; i < 4; i++) if (imm >> i & 1) r.d[i] = 0; *d = r; return p; }
    case 0x22: if (c->rex & 8) { u64 v = rd_rm(c, 3); d->q[*p++ & 1] = v; } else { u32 v = (u32)rd_rm(c, 2); d->d[*p++ & 3] = v; } return p;
    }
    s = src(c, &t); imm = *p++;
    switch (op) {
    case 0x08: EACH(4, r.d[i] = FNAN(s->d[i]) ? s->d[i] | 0x400000 : u_of(rnd(c, f_of(s->d[i]), imm)));
    case 0x09: EACH(2, r.q[i] = DNAN(s->q[i]) ? s->q[i] | 0x8000000000000ull : q_of(rnd(c, d_of(s->q[i]), imm)));
    case 0x0C: EACH(4, if (imm >> i & 1) r.d[i] = s->d[i]);
    case 0x0D: EACH(2, if (imm >> i & 1) r.q[i] = s->q[i]);
    case 0x0E: EACH(8, if (imm >> i & 1) r.w[i] = s->w[i]);
    case 0x0F: EACH(16, int k = i + imm; r.b[i] = k < 16 ? s->b[k] : k < 32 ? a.b[k - 16] : 0);
    case 0x40: { u32 v[4], x; for (i = 0; i < 4; i++) v[i] = imm >> (4 + i) & 1 ? f32op(O_MUL, a.d[i], s->d[i]) : 0; x = f32op(O_ADD, f32op(O_ADD, v[0], v[1]), f32op(O_ADD, v[2], v[3])); for (i = 0; i < 4; i++) r.d[i] = imm >> i & 1 ? x : 0; break; }
    case 0x41: { u64 v[2], x; for (i = 0; i < 2; i++) v[i] = imm >> (4 + i) & 1 ? f64op(O_MUL, a.q[i], s->q[i]) : 0; x = f64op(O_ADD, v[0], v[1]); for (i = 0; i < 2; i++) r.q[i] = imm >> i & 1 ? x : 0; break; }
    case 0x42: { int k, so = (imm & 3) * 4, ao = imm & 4; for (i = 0; i < 8; i++) { int sum = 0; for (k = 0; k < 4; k++) { int v = a.b[ao + i + k] - s->b[so + k]; sum += v < 0 ? -v : v; } r.w[i] = sum; } break; }
    case 0x60: case 0x61: case 0x62: case 0x63: pcmpstr(c, op, &a, s, imm); return p;
    default: fault(c, 0xC000001Du, 0, 0);
    }
    *d = r; return p;
}

static const u8 *sse_op(CPU *c, const u8 *p, int op)
{
    int pf = c->rep == 0xF3 ? 2 : c->rep == 0xF2 ? 3 : c->o16 ? 1 : 0, i; XMM t, r, a, *d; const XMM *s;
    static const u8 arith[8] = { O_ADD, O_MUL, 0, 0, O_SUB, O_MIN, O_DIV, O_MAX };
#define ILL fault(c, 0xC000001Du, 0, 0)
    if (op == 0x38) return op38(c, p);
    if (op == 0x3A) return op3a(c, p);
    if (op == 0x77) { c->fpu[2] = 0xFFFFFFFF; return p; }
    p = modrm(c, p, (op >= 0x70 && op <= 0x73) || op == 0xC2 || op == 0xC4 || op == 0xC5 || op == 0xC6);
    d = &c->x[c->reg];
    switch (op) {
    case 0x10: case 0x28: case 0x6F: case 0xF0:
        if (op == 0x6F && !pf) ILL;
        if (op == 0x10 && pf == 2) { if (c->mod == 3) d->d[0] = c->x[c->rm].d[0]; else { u32 v = rd32(c, c->ea); d->d[0] = v; d->d[1] = 0; d->q[1] = 0; } return p; }
        if (op == 0x10 && pf == 3) { if (c->mod == 3) d->q[0] = c->x[c->rm].q[0]; else { u64 v = rd64(c, c->ea); d->q[0] = v; d->q[1] = 0; } return p; }
        src(c, &t); *d = t; return p;
    case 0x11: case 0x29: case 0x7F: case 0x2B: case 0xE7:
        if ((op == 0x7F || op == 0xE7) && !pf) ILL;
        if (op == 0x11 && pf == 2) { if (c->mod == 3) c->x[c->rm].d[0] = d->d[0]; else wrm(c, c->ea, 2, d->d[0]); return p; }
        if (op == 0x11 && pf == 3) { if (c->mod == 3) c->x[c->rm].q[0] = d->q[0]; else wrm(c, c->ea, 3, d->q[0]); return p; }
        store16(c, d); return p;
    case 0x12:
        if (pf == 2) { s = src(c, &t); d->d[0] = d->d[1] = s->d[0]; d->d[2] = d->d[3] = s->d[2]; return p; }
        if (pf == 3) { u64 v = src64(c); d->q[0] = d->q[1] = v; return p; }
        d->q[0] = c->mod == 3 ? c->x[c->rm].q[1] : rd64(c, c->ea); return p;
    case 0x16:
        if (pf == 2) { s = src(c, &t); d->d[0] = d->d[1] = s->d[1]; d->d[2] = d->d[3] = s->d[3]; return p; }
        d->q[1] = src64(c); return p;
    case 0x13: wrm(c, c->ea, 3, d->q[0]); return p;
    case 0x17: wrm(c, c->ea, 3, d->q[1]); return p;
    case 0x14: s = src(c, &t); a = *d; if (pf) { d->q[1] = s->q[0]; } else { d->d[1] = s->d[0]; d->d[2] = a.d[1]; d->d[3] = s->d[1]; } return p;
    case 0x15: s = src(c, &t); a = *d; if (pf) { d->q[0] = a.q[1]; d->q[1] = s->q[1]; } else { d->d[0] = a.d[2]; d->d[1] = s->d[2]; d->d[2] = a.d[3]; d->d[3] = s->d[3]; } return p;
    case 0x2A: { u64 v; s64 n; volatile double x; volatile float f;
        if (pf < 2) ILL;
        v = rd_rm(c, c->rex & 8 ? 3 : 2); n = c->rex & 8 ? (s64)v : (s32)v;
        if (pf == 2) { __asm__ __volatile__("fildll %1\n\tfstps %0" : "=m"(f) : "m"(n)); d->f[0] = f; } else { __asm__ __volatile__("fildll %1\n\tfstpl %0" : "=m"(x) : "m"(n)); { DB q; q.d = x; d->q[0] = q.u; } }
        return p; }
    case 0x2C: case 0x2D: { double x; if (pf < 2) ILL; x = pf == 2 ? f_of(src32(c)) : d_of(src64(c)); wrr(c, c->reg, c->rex & 8 ? 3 : 2, toint(c, x, c->rex & 8, op == 0x2C)); return p; }
    case 0x2E: case 0x2F: { int un; double x, y;
        if (pf) { u64 b = src64(c); un = DNAN(d->q[0]) || DNAN(b); x = d_of(d->q[0]); y = d_of(b); } else { u32 b = src32(c); un = FNAN(d->d[0]) || FNAN(b); x = f_of(d->d[0]); y = f_of(b); }
        setf(c, un ? F_Z | F_P | F_C : x == y ? F_Z : x < y ? F_C : 0); return p; }
    case 0x50: a = c->x[c->rm]; c->r[c->reg] = pf ? (a.d[1] >> 31) | (a.d[3] >> 31) << 1 : (a.d[0] >> 31) | (a.d[1] >> 31) << 1 | (a.d[2] >> 31) << 2 | (a.d[3] >> 31) << 3; return p;
    case 0x51:
        switch (pf) { case 0: s = src(c, &t); for (i = 0; i < 4; i++) d->d[i] = f32op(O_SQRT, 0, s->d[i]); break; case 1: s = src(c, &t); for (i = 0; i < 2; i++) d->q[i] = f64op(O_SQRT, 0, s->q[i]); break;
            case 2: d->d[0] = f32op(O_SQRT, 0, src32(c)); break; default: d->q[0] = f64op(O_SQRT, 0, src64(c)); } return p;
    case 0x52: case 0x53: { int n = pf ? 1 : 4; if (pf) t.d[0] = src32(c); else src(c, &t);
        for (i = 0; i < n; i++) { FL v; v.u = t.d[i]; if (FNAN(v.u)) v.u |= 0x400000; else if (op == 0x53) v.f = (float)(1.0 / v.f); else if (!(v.u << 1)) v.u = (v.u & 0x80000000u) | 0x7f800000u; else v.f = (float)(1.0 / fsqrt_(v.f)); d->d[i] = v.u; } return p; }
    case 0x54: s = src(c, &t); d->q[0] &= s->q[0]; d->q[1] &= s->q[1]; return p;
    case 0x55: s = src(c, &t); d->q[0] = ~d->q[0] & s->q[0]; d->q[1] = ~d->q[1] & s->q[1]; return p;
    case 0x56: s = src(c, &t); d->q[0] |= s->q[0]; d->q[1] |= s->q[1]; return p;
    case 0x57: s = src(c, &t); d->q[0] ^= s->q[0]; d->q[1] ^= s->q[1]; return p;
    case 0x58: case 0x59: case 0x5C: case 0x5D: case 0x5E: case 0x5F: { int o = arith[op & 7];
        switch (pf) { case 0: s = src(c, &t); for (i = 0; i < 4; i++) d->d[i] = f32op(o, d->d[i], s->d[i]); break; case 1: s = src(c, &t); for (i = 0; i < 2; i++) d->q[i] = f64op(o, d->q[i], s->q[i]); break;
            case 2: d->d[0] = f32op(o, d->d[0], src32(c)); break; default: d->q[0] = f64op(o, d->q[0], src64(c)); } return p; }
    case 0x5A:
        switch (pf) { case 0: { u64 v = src64(c); d->q[0] = f2d((u32)v); d->q[1] = f2d((u32)(v >> 32)); break; } case 1: s = src(c, &t); d->d[0] = d2f(s->q[0]); d->d[1] = d2f(s->q[1]); d->q[1] = 0; break;
            case 2: d->q[0] = f2d(src32(c)); break; default: d->d[0] = d2f(src64(c)); } return p;
    case 0x5B: s = src(c, &t);
        if (pf == 3) ILL;
        for (i = 0; i < 4; i++) d->d[i] = pf == 0 ? u_of((double)s->sd[i]) : (u32)toint(c, f_of(s->d[i]), 0, pf == 2); return p;
    case 0xE6:
        if (pf == 2) { u64 v = src64(c); d->q[0] = q_of((double)(s32)v); d->q[1] = q_of((double)(s32)(v >> 32)); return p; }
        s = src(c, &t); d->d[0] = (u32)toint(c, d_of(s->q[0]), 0, pf == 1); d->d[1] = (u32)toint(c, d_of(s->q[1]), 0, pf == 1); d->q[1] = 0; return p;
    case 0x6E: { u64 v; if (!c->o16) ILL; v = rd_rm(c, c->rex & 8 ? 3 : 2); d->q[0] = v; d->q[1] = 0; return p; }
    case 0x7E:
        if (pf == 2) { u64 v = src64(c); d->q[0] = v; d->q[1] = 0; return p; }
        if (!c->o16) ILL; wr_rm(c, c->rex & 8 ? 3 : 2, c->rex & 8 ? d->q[0] : d->d[0]); return p;
    case 0xD6: if (pf != 1) ILL; if (c->mod == 3) { c->x[c->rm].q[0] = d->q[0]; c->x[c->rm].q[1] = 0; } else wrm(c, c->ea, 3, d->q[0]); return p;
    case 0x70: if (!pf) ILL; s = src(c, &t); i = *p++; r = *s;
        if (pf == 1) { r.d[0] = s->d[i & 3]; r.d[1] = s->d[(i >> 2) & 3]; r.d[2] = s->d[(i >> 4) & 3]; r.d[3] = s->d[(i >> 6) & 3]; }
        else { int b = pf == 2 ? 4 : 0; r.w[b] = s->w[b + (i & 3)]; r.w[b + 1] = s->w[b + ((i >> 2) & 3)]; r.w[b + 2] = s->w[b + ((i >> 4) & 3)]; r.w[b + 3] = s->w[b + ((i >> 6) & 3)]; }
        *d = r; return p;
    case 0x71: case 0x72: case 0x73: { int n = *p++, k = c->reg & 7; d = &c->x[c->rm]; if (!pf || c->mod != 3) ILL;
        if (op == 0x73 && (k == 3 || k == 7)) { a = *d; for (i = 0; i < 16; i++) { int j = k == 3 ? i + n : i - n; d->b[i] = j >= 0 && j < 16 ? a.b[j] : 0; } return p; }
        t.q[0] = n; t.q[1] = 0; i = k == 2 ? 0xD0 : k == 4 ? 0xE0 : k == 6 ? 0xF0 : 0; if (!i || (op == 0x73 && k == 4)) ILL; pint(i | (op & 3), d, &t); return p; }
    case 0x7C: case 0x7D: case 0xD0: s = src(c, &t); a = *d;
        if (op == 0xD0) { if (pf == 1) { d->q[0] = f64op(O_SUB, a.q[0], s->q[0]); d->q[1] = f64op(O_ADD, a.q[1], s->q[1]); } else for (i = 0; i < 4; i++) d->d[i] = f32op(i & 1 ? O_ADD : O_SUB, a.d[i], s->d[i]); return p; }
        i = op == 0x7C ? O_ADD : O_SUB;
        if (pf == 1) { d->q[0] = f64op(i, a.q[0], a.q[1]); d->q[1] = f64op(i, s->q[0], s->q[1]); } else { d->d[0] = f32op(i, a.d[0], a.d[1]); d->d[1] = f32op(i, a.d[2], a.d[3]); d->d[2] = f32op(i, s->d[0], s->d[1]); d->d[3] = f32op(i, s->d[2], s->d[3]); }
        return p;
    case 0xC2:
        switch (pf) { case 0: s = src(c, &t); for (i = 0; i < 4; i++) d->d[i] = f32cmp(d->d[i], s->d[i], *p); break; case 1: s = src(c, &t); for (i = 0; i < 2; i++) d->q[i] = f64cmp(d->q[i], s->q[i], *p); break;
            case 2: d->d[0] = f32cmp(d->d[0], src32(c), *p); break; default: d->q[0] = f64cmp(d->q[0], src64(c), *p); } return p + 1;
    case 0xC4: { u32 v; if (!pf) ILL; v = c->mod == 3 ? (u32)c->r[c->rm] : (u32)rdm(c, c->ea, 1); d->w[*p++ & 7] = (u16)v; return p; }
    case 0xC5: if (!pf || c->mod != 3) ILL; c->r[c->reg] = c->x[c->rm].w[*p++ & 7]; return p;
    case 0xC6: s = src(c, &t); a = *d; i = *p++; if (pf) { d->q[0] = a.q[i & 1]; d->q[1] = s->q[(i >> 1) & 1]; } else { d->d[0] = a.d[i & 3]; d->d[1] = a.d[(i >> 2) & 3]; d->d[2] = s->d[(i >> 4) & 3]; d->d[3] = s->d[(i >> 6) & 3]; } return p;
    case 0xD7: { u32 v = 0; if (!pf || c->mod != 3) ILL; for (i = 0; i < 16; i++) v |= (u32)(c->x[c->rm].b[i] >> 7) << i; c->r[c->reg] = v; return p; }
    case 0xF7: { u64 ea = c->r[RDI]; if (!pf) ILL; if (c->a32) ea = (u32)ea; ea += segbase(c); for (i = 0; i < 16; i++) if (c->x[c->rm].b[i] & 0x80) wrm(c, ea + i, 0, d->b[i]); return p; }
    }
    if (pf != 1) ILL;                                            /* MMX registers: not offered */
    s = src(c, &t);
    if (!pint(op, d, s)) ILL;
    return p;
}
