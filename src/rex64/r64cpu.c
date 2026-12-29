/*
 * RetroExtender - REX64: x64 interpreter for processors without long mode.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * Written for this project from the processors' manuals.  Plain i586 code
 * (CMPXCHG8B is needed, SSE is not): all SSE instructions are done with
 * integers and the x87 unit, so it runs where neither the processor nor
 * Windows knows XMM registers (NT 3.1).
 *
 * Flags are lazy: cc_op says how to get them from the last operation, whose
 * operands and result are kept sign-extended to 64 bits (order and equality
 * are kept by that for every operand size, so conditions need no size).
 */
#include "r64cpu.h"

enum { CC_FLAGS, CC_ADD, CC_SUB, CC_RES };      /* RES: ZF SF PF from cc_r, CF OF AF from cc_f */
#define F_C 1u
#define F_P 4u
#define F_A 0x10u
#define F_Z 0x40u
#define F_S 0x80u
#define F_D 0x400u
#define F_O 0x800u
#define F_ALL (F_C|F_P|F_A|F_Z|F_S|F_O)

#define ST_AV    0xC0000005u
#define ST_ILL   0xC000001Du
#define ST_PRIV  0xC0000096u
#define ST_DIV0  0xC0000094u
#define ST_IOVF  0xC0000095u
#define ST_BP    0x80000003u
#define ST_STEP  0x80000004u
#define ST_MISAL 0x80000002u

#define likely(x)   __builtin_expect(!!(x), 1)
#define unlikely(x) __builtin_expect(!!(x), 0)
#define NOINL __attribute__((noinline))

R64WIN r64_win[R64_MAXWIN]; volatile int r64_nwin;

static void NOINL __attribute__((noreturn)) fault(CPU *c, u32 code, u64 i0, u64 i1)
{
    c->ev = EV_FAULT; c->code = code; c->info[0] = i0; c->info[1] = i1;
    __builtin_longjmp(c->jb, 1);
}
static u8 * NOINL hiaddr(CPU *c, u64 a, int wr)
{
    int i;
    for (i = 0; i < r64_nwin; i++) if (a >= r64_win[i].lo && a < r64_win[i].hi) return (u8*)(r64_win[i].host + (u32)(a - r64_win[i].lo));
    if ((s64)a >> 47 != 0 && (s64)a >> 47 != -1) fault(c, ST_AV, 0, ~0ull);          /* not canonical: #GP, Windows says -1 */
    fault(c, ST_AV, wr, a);
}
static inline u8 *H(CPU *c, u64 a, int wr) { return likely(!(u32)(a >> 32)) ? (u8*)(u32)a : hiaddr(c, a, wr); }

/* an access violation of the host inside the interpreter: back to cpu_run with the guest's address */
static int __cdecl seh_handler(u32 *rec, void **frame, u32 *ctx, void *disp)
{
    CPU *c = (CPU*)frame[2]; u32 a, i; (void)disp;
    if (rec[1] & 6) return 1;                                   /* unwinding: nothing to do */
    c->ev = EV_FAULT; c->code = rec[0]; c->info[0] = c->info[1] = 0;
    if (rec[0] == ST_AV && rec[4] >= 2) {
        a = rec[6]; c->info[0] = rec[5]; c->info[1] = a;
        for (i = 0; i < (u32)r64_nwin; i++) if (a >= r64_win[i].host && a - r64_win[i].host < (u32)(r64_win[i].hi - r64_win[i].lo) && (u32)(c->rip >> 32)) c->info[1] = r64_win[i].lo + (a - r64_win[i].host);
    } else if (rec[0] == 0xC0000006u || rec[0] == 0x80000001u) { c->info[0] = rec[5]; c->info[1] = rec[6]; }
    else if (rec[0] != ST_AV) return 1;                         /* not ours (0xC00000FD, 0xC0000005 without address ...) */
    {   /* go on at the recovery point: the CONTEXT's Eip and Esp */
        extern void r64_recover(void);
        ctx[0xB8/4] = (u32)r64_recover; ctx[0xB0/4] = (u32)c;   /* Eip, Eax */
    }
    return 0;                                                   /* ExceptionContinueExecution */
}
void __attribute__((noreturn, used)) r64_recover2(CPU *c) { __builtin_longjmp(c->jb, 1); }
__asm__(".text\n.globl _r64_recover\n_r64_recover:\n cld\n subl $64,%esp\n andl $-16,%esp\n movl %eax,(%esp)\n call _r64_recover2\n");

/* ---- memory ---- */
static inline u64 rd64(CPU *c, u64 a) { return *(volatile u64*)H(c, a, 0); }
static inline u32 rd32(CPU *c, u64 a) { return *(volatile u32*)H(c, a, 0); }
static inline u64 rdm(CPU *c, u64 a, int sz)
{
    u8 *p = H(c, a, 0);
    switch (sz) { case 0: return *p; case 1: return *(u16*)p; case 2: return *(u32*)p; default: return *(u64*)p; }
}
static inline void wrm(CPU *c, u64 a, int sz, u64 v)
{
    u8 *p = H(c, a, 1);
    switch (sz) { case 0: *p = (u8)v; break; case 1: *(u16*)p = (u16)v; break; case 2: *(u32*)p = (u32)v; break;
        default: ((volatile u32*)p)[1] = (u32)(v >> 32); ((volatile u32*)p)[0] = (u32)v; }   /* the upper half first: a fault at a page's end leaves nothing half done */
}
static inline int cas64(volatile u64 *p, u64 *old, u64 nv)
{
    u32 lo = (u32)*old, hi = (u32)(*old >> 32); u8 ok;
    __asm__ __volatile__("lock; cmpxchg8b %1; sete %0" : "=q"(ok), "+m"(*p), "+a"(lo), "+d"(hi) : "b"((u32)nv), "c"((u32)(nv >> 32)) : "cc");
    *old = (u64)hi << 32 | lo; return ok;
}
static int cas(CPU *c, u64 a, int sz, u64 *old, u64 nv)         /* *old: what was expected / what was there */
{
    u8 *p = H(c, a, 1), ok; u32 o = (u32)*old, n = (u32)nv;
    switch (sz) {
    case 0: __asm__ __volatile__("lock; cmpxchgb %b3,%1; sete %0" : "=q"(ok), "+m"(*p), "+a"(o) : "q"(n) : "cc"); *old = (u8)o; return ok;
    case 1: __asm__ __volatile__("lock; cmpxchgw %w3,%1; sete %0" : "=q"(ok), "+m"(*(u16*)p), "+a"(o) : "r"(n) : "cc"); *old = (u16)o; return ok;
    case 2: __asm__ __volatile__("lock; cmpxchgl %3,%1; sete %0" : "=q"(ok), "+m"(*(u32*)p), "+a"(o) : "r"(n) : "cc"); *old = o; return ok;
    default: return cas64((volatile u64*)p, old, nv);
    }
}
/* ADC and SBB must not have changed the carry when the write faults */
static void wprobe(CPU *c, u64 a) { u8 *p = H(c, a, 1); __asm__ __volatile__("lock; orb $0,%0" : "+m"(*p) : : "cc"); }
static volatile s32 big_lock;                                   /* CMPXCHG16B: among themselves only */
extern void __stdcall r64_yield(void);

/* ---- registers ---- */
#define NEEDREX (c->rex)
static inline u8 *reg8(CPU *c, int n) { return (!c->rex && n >= 4 && n < 8) ? (u8*)&c->r[n - 4] + 1 : (u8*)&c->r[n]; }
static inline u64 rdr(CPU *c, int n, int sz)
{
    switch (sz) { case 0: return *reg8(c, n); case 1: return (u16)c->r[n]; case 2: return (u32)c->r[n]; default: return c->r[n]; }
}
static inline void wrr(CPU *c, int n, int sz, u64 v)
{
    switch (sz) { case 0: *reg8(c, n) = (u8)v; break; case 1: *(u16*)&c->r[n] = (u16)v; break; case 2: c->r[n] = (u32)v; break; default: c->r[n] = v; }
}
static inline s64 sx(u64 v, int sz) { switch (sz) { case 0: return (s8)v; case 1: return (s16)v; case 2: return (s32)v; default: return (s64)v; } }
static inline u64 zx(u64 v, int sz) { switch (sz) { case 0: return (u8)v; case 1: return (u16)v; case 2: return (u32)v; default: return v; } }

/* ---- flags ---- */
static inline int par(u32 v) { v ^= v >> 4; return !((0x6996 >> (v & 15)) & 1); }
static inline int get_cf(CPU *c)
{
    switch (c->cc_op) { case CC_ADD: return (u64)c->cc_r < (u64)c->cc_a; case CC_SUB: return (u64)c->cc_a < (u64)c->cc_b; default: return c->cc_f & 1; }
}
static u32 NOINL flags(CPU *c)
{
    u32 f; s64 a = c->cc_a, b = c->cc_b, r = c->cc_r;
    switch (c->cc_op) {
    case CC_FLAGS: return c->cc_f & F_ALL;
    case CC_ADD: f = ((u64)r < (u64)a ? F_C : 0) | (((a ^ r) & (b ^ r)) < 0 ? F_O : 0) | ((u32)(a ^ b ^ r) & F_A); break;
    case CC_SUB: f = ((u64)a < (u64)b ? F_C : 0) | (((a ^ b) & (a ^ r)) < 0 ? F_O : 0) | ((u32)(a ^ b ^ r) & F_A); break;
    default: f = c->cc_f & (F_C | F_O | F_A); break;
    }
    return f | (r == 0 ? F_Z : 0) | (r < 0 ? F_S : 0) | (par((u8)r) ? F_P : 0);
}
static inline void setf(CPU *c, u32 f) { c->cc_op = CC_FLAGS; c->cc_f = f; }
static inline void setres(CPU *c, s64 r, u32 f) { c->cc_op = CC_RES; c->cc_f = f; c->cc_r = r; }
u32 cpu_getflags(CPU *c) { return flags(c) | 0x202 | (c->df ? F_D : 0); }
void cpu_setflags(CPU *c, u32 f) { setf(c, f & F_ALL); c->df = (f & F_D) != 0; }
static int cond(CPU *c, int cc)
{
    int r; u32 f; s64 a, b;
    if (c->cc_op == CC_SUB) {
        a = c->cc_a; b = c->cc_b;
        switch (cc >> 1) {
        case 1: r = (u64)a < (u64)b; break;
        case 2: r = a == b; break;
        case 3: r = (u64)a <= (u64)b; break;
        case 4: r = c->cc_r < 0; break;
        case 6: r = a < b; break;
        case 7: r = a <= b; break;
        default: f = flags(c); r = cc >> 1 ? !!(f & F_P) : !!(f & F_O); break;
        }
        return r ^ (cc & 1);
    }
    f = flags(c);
    switch (cc >> 1) {
    case 0: r = f & F_O; break;
    case 1: r = f & F_C; break;
    case 2: r = f & F_Z; break;
    case 3: r = f & (F_C | F_Z); break;
    case 4: r = f & F_S; break;
    case 5: r = f & F_P; break;
    case 6: r = !(f & F_S) != !(f & F_O); break;
    default: r = (f & F_Z) || !(f & F_S) != !(f & F_O); break;
    }
    return (r != 0) ^ (cc & 1);
}

/* ---- arithmetic ---- */
static u64 alu(CPU *c, int op, u64 ua, u64 ub, int sz, int cf)
{
    s64 a = sx(ua, sz), b = sx(ub, sz), r;
    switch (op) {
    case 0: r = sx(a + b, sz); c->cc_op = CC_ADD; c->cc_a = a; c->cc_b = b; c->cc_r = r; return r;
    case 1: r = a | b; setres(c, r, 0); return r;
    case 2: r = sx(a + b + cf, sz); setres(c, r, ((cf ? (u64)r <= (u64)a : (u64)r < (u64)a) ? F_C : 0) | (((a ^ r) & (b ^ r)) < 0 ? F_O : 0) | ((u32)(a ^ b ^ r) & F_A)); return r;
    case 3: r = sx(a - b - cf, sz); setres(c, r, ((cf ? (u64)a <= (u64)b : (u64)a < (u64)b) ? F_C : 0) | (((a ^ b) & (a ^ r)) < 0 ? F_O : 0) | ((u32)(a ^ b ^ r) & F_A)); return r;
    case 4: r = a & b; setres(c, r, 0); return r;
    case 6: r = a ^ b; setres(c, r, 0); return r;
    default: r = sx(a - b, sz); c->cc_op = CC_SUB; c->cc_a = a; c->cc_b = b; c->cc_r = r; return r;
    }
}
static u64 shift(CPU *c, int op, u64 v, u32 n, int sz)
{
    int bits = 8 << sz, cf; u64 r; s64 s; u32 f;
    n &= sz == 3 ? 63 : 31;
    if (!n) return v;
    v = zx(v, sz);
    switch (op) {
    case 0: case 1:
        f = flags(c) & ~(F_C | F_O); n &= bits - 1;
        if (op == 0) { r = n ? zx(v << n | v >> (bits - n), sz) : v; cf = r & 1; f |= (cf ? F_C : 0) | (((r >> (bits - 1)) & 1) ^ cf ? F_O : 0); }
        else { r = n ? zx(v >> n | v << (bits - n), sz) : v; cf = (r >> (bits - 1)) & 1; f |= (cf ? F_C : 0) | (((r >> (bits - 2)) & 1) ^ cf ? F_O : 0); }
        setf(c, f); return r;
    case 2: case 3:
        f = flags(c); cf = f & 1; f &= ~(F_C | F_O);
        if (sz < 2) n %= bits + 1;
        r = v;
        if (op == 2) { while (n--) { int t = (r >> (bits - 1)) & 1; r = zx(r << 1 | cf, sz); cf = t; } f |= (((r >> (bits - 1)) & 1) ^ cf) ? F_O : 0; }
        else { while (n--) { int t = r & 1; r = r >> 1 | (u64)cf << (bits - 1); cf = t; } f |= (((r >> (bits - 1)) ^ (r >> (bits - 2))) & 1) ? F_O : 0; }
        setf(c, f | (cf ? F_C : 0)); return r;
    case 4: case 6:
        if (n > (u32)bits) { setres(c, 0, 0); return 0; }
        cf = (v >> (bits - n)) & 1; r = n < 64 ? zx(v << n, sz) : 0; setres(c, sx(r, sz), (cf ? F_C : 0) | ((((r >> (bits - 1)) & 1) ^ cf) ? F_O : 0)); return r;
    case 5:
        if (n > (u32)bits) { setres(c, 0, 0); return 0; }
        cf = (v >> (n - 1)) & 1; r = v >> n; setres(c, sx(r, sz), (cf ? F_C : 0) | ((v >> (bits - 1)) & 1 ? F_O : 0)); return r;
    default:
        s = sx(v, sz); if (n >= (u32)bits) { cf = s < 0; s = s < 0 ? -1 : 0; } else { cf = (s >> (n - 1)) & 1; s >>= n; }
        setres(c, s, cf ? F_C : 0); return s;
    }
}
static void mul64(u64 a, u64 b, u64 *lo, u64 *hi)
{
    u64 p0 = (u64)(u32)a * (u32)b, p1 = (u64)(u32)(a >> 32) * (u32)b, p2 = (u64)(u32)a * (u32)(b >> 32), p3 = (u64)(u32)(a >> 32) * (u32)(b >> 32);
    u64 m = (p0 >> 32) + (u32)p1 + (u32)p2;
    *lo = m << 32 | (u32)p0; *hi = p3 + (p1 >> 32) + (p2 >> 32) + (m >> 32);
}
static void imul64(u64 a, u64 b, u64 *lo, u64 *hi)
{
    mul64(a, b, lo, hi); if ((s64)a < 0) *hi -= b; if ((s64)b < 0) *hi -= a;
}
static int div128(u64 hi, u64 lo, u64 d, u64 *q, u64 *r)        /* 0: overflow */
{
    int i; u64 x;
    if (hi >= d) return 0;
    if (!hi) { if (!((lo | d) >> 32)) { *q = (u32)lo / (u32)d; *r = (u32)lo % (u32)d; } else { *q = lo / d; *r = lo - *q * d; } return 1; }
    for (i = 0, x = 0; i < 64; i++) { int t = (s64)hi < 0; hi = hi << 1 | lo >> 63; lo <<= 1; x <<= 1; if (t || hi >= d) { hi -= d; x |= 1; } }
    *q = x; *r = hi; return 1;
}

/* ---- CPUID: what this engine can do ---- */
void cpu_cpuid(u32 leaf, u32 sub, u32 *o)
{
    static const char brand[49] = "RetroExtender x64 interpreter (REX64)           ";
    (void)sub; o[0] = o[1] = o[2] = o[3] = 0;
    switch (leaf) {
    case 0: o[0] = 7; o[1] = 0x756e6547; o[3] = 0x49656e69; o[2] = 0x6c65746e; break;          /* programs pick code by the maker: GenuineIntel */
    case 1: o[0] = 0x000006F6; o[1] = 0x00010800;                                              /* family 6 model 15 */
        o[2] = 1u | 1u << 9 | 1u << 13 | 1u << 19 | 1u << 20 | 1u << 22 | 1u << 23;            /* SSE3 SSSE3 CX16 SSE4.1 SSE4.2 MOVBE POPCNT */
        o[3] = 1u | 1u << 4 | 1u << 5 | 1u << 8 | 1u << 11 | 1u << 15 | 1u << 19 | 1u << 23 | 1u << 24 | 1u << 25 | 1u << 26; break;  /* FPU TSC MSR CX8 SEP CMOV CLFSH MMX FXSR SSE SSE2 */
    case 0x80000000u: o[0] = 0x80000008u; break;
    case 0x80000001u: o[2] = 1; o[3] = 1u << 29 | 1u << 20 | 1u << 11; break;                  /* LAHF ; LM NX SYSCALL */
    case 0x80000002u: case 0x80000003u: case 0x80000004u: { int i; for (i = 0; i < 4; i++) o[i] = ((const u32*)brand)[(leaf - 0x80000002u) * 4 + i]; break; }
    case 0x80000008u: o[0] = 0x3028; break;
    }
}

/* ---- effective address: the ModRM byte at pc ---- */
static inline u64 segbase(CPU *c) { return c->seg == 0x65 ? c->gsbase : c->seg == 0x64 ? c->fsbase : 0; }
static const u8 *modrm(CPU *c, const u8 *p, int imm)            /* imm: bytes that follow (for rip-relative) */
{
    u32 m = *p++, mod = m >> 6, rm = m & 7; u64 a;
    c->mod = mod; c->reg = ((m >> 3) & 7) | ((c->rex & 4) << 1); c->rm = rm | ((c->rex & 1) << 3);
    if (mod == 3) return p;
    if (rm == 4) {
        u32 s = *p++, i = ((s >> 3) & 7) | ((c->rex & 2) << 2), b = s & 7;
        if (b == 5 && !mod) { a = (s64)*(s32*)p; p += 4; } else a = c->r[b | ((c->rex & 1) << 3)];
        if (i != 4) a += c->r[i] << (s >> 6);
    } else if (rm == 5 && !mod) { a = (s64)*(s32*)p; p += 4; a += (u64)(u32)p + c->delta + imm; }
    else a = c->r[c->rm];
    if (mod == 1) a += (s64)(s8)*p++; else if (mod == 2) { a += (s64)*(s32*)p; p += 4; }
    if (unlikely(c->a32)) a = (u32)a;
    if (unlikely(c->seg)) a += segbase(c);
    c->ea = a;
    return p;
}
static inline u64 rd_rm(CPU *c, int sz) { return c->mod == 3 ? rdr(c, c->rm, sz) : rdm(c, c->ea, sz); }
static inline void wr_rm(CPU *c, int sz, u64 v) { if (c->mod == 3) wrr(c, c->rm, sz, v); else wrm(c, c->ea, sz, v); }

/* read - change - write of r/m, atomic when it carries LOCK */
#define RMW(sz, OLD, EXPR) do { \
    if (c->mod == 3) { u64 OLD = rdr(c, c->rm, sz); wrr(c, c->rm, sz, (EXPR)); } \
    else if (!c->lock) { u64 OLD = rdm(c, c->ea, sz); wrm(c, c->ea, sz, (EXPR)); } \
    else { u64 o_ = rdm(c, c->ea, sz); for (;;) { u64 OLD = o_, n_; n_ = (EXPR); if (cas(c, c->ea, sz, &o_, n_)) break; } } } while (0)

#include "r64sse.h"
#include "r64x87.h"

/* ---- string instructions ---- */
static void string_op(CPU *c, int op, int sz)
{
    int rep = c->rep, n = 1 << sz; s64 st = c->df ? -n : n; u64 a = 0, b = 0, sb = segbase(c), cnt, m = c->a32 ? 0xffffffffull : ~0ull;
#define CX (c->r[RCX] & m)
#define ADV(r_) c->r[r_] = (c->r[r_] + st) & m
#define DECC   c->r[RCX] = (c->r[RCX] - 1) & m
    if (rep && !CX) return;
    switch (op) {
    case 0xA4: /* movs */
    case 0xAA: /* stos */
        if (rep && !c->df && m == ~0ull) {                      /* whole runs, page by page (a fault leaves the registers right) */
            u64 v = c->r[RAX];
            while ((cnt = c->r[RCX]) != 0) {
                u32 k, left = 0x1000 - ((u32)c->r[RDI] & 0xfff); u8 *d, *s = 0;
                if (op == 0xA4) { u32 l2 = 0x1000 - ((u32)(c->r[RSI] + sb) & 0xfff); if (l2 < left) left = l2; }
                k = left >> sz; if (!k) k = 1;
                if (cnt < k) k = (u32)cnt;
                d = H(c, c->r[RDI], 1);
                if (op == 0xA4) {
                    u32 i, by = k << sz; s = H(c, c->r[RSI] + sb, 0);
                    if (d > s && d < s + 16) for (i = 0; i < by; i += n) switch (sz) { case 0: d[i] = s[i]; break; case 1: *(u16*)(d + i) = *(u16*)(s + i); break; case 2: *(u32*)(d + i) = *(u32*)(s + i); break; default: *(u64*)(d + i) = *(u64*)(s + i); }
                    else { u32 dw = by >> 2, rest = by & 3, di = (u32)d, si = (u32)s; __asm__ __volatile__("rep; movsl; movl %3,%%ecx; rep; movsb" : "+D"(di), "+S"(si), "+c"(dw) : "r"(rest) : "memory"); }
                    c->r[RSI] += by;
                } else {
                    u32 i;
                    switch (sz) { case 0: for (i = 0; i < k; i++) d[i] = (u8)v; break; case 1: for (i = 0; i < k; i++) ((u16*)d)[i] = (u16)v; break;
                        case 2: for (i = 0; i < k; i++) ((u32*)d)[i] = (u32)v; break; default: for (i = 0; i < k; i++) ((u64*)d)[i] = v; }
                }
                c->r[RDI] += k << sz; c->r[RCX] -= k;
            }
            return;
        }
        do {
            a = op == 0xA4 ? rdm(c, (c->r[RSI] & m) + sb, sz) : c->r[RAX];
            wrm(c, c->r[RDI] & m, sz, a); if (op == 0xA4) ADV(RSI); ADV(RDI); if (rep) DECC;
        } while (rep && CX);
        return;
    case 0xA6: /* cmps */
        do { a = rdm(c, (c->r[RSI] & m) + sb, sz); b = rdm(c, c->r[RDI] & m, sz); ADV(RSI); ADV(RDI); if (!rep) break; DECC; if ((a == b) != (rep == 0xF3)) break; } while (CX);
        alu(c, 7, a, b, sz, 0); return;
    case 0xAE: /* scas */
        a = zx(c->r[RAX], sz);
        do { b = rdm(c, c->r[RDI] & m, sz); ADV(RDI); if (!rep) break; DECC; if ((a == b) != (rep == 0xF3)) break; } while (CX);
        alu(c, 7, a, b, sz, 0); return;
    case 0xAC: /* lods */
        do { a = rdm(c, (c->r[RSI] & m) + sb, sz); ADV(RSI); { u32 x = c->rex; c->rex = 0x40; wrr(c, RAX, sz, a); c->rex = x; } if (rep) DECC; } while (rep && CX);
        return;
    }
}

static inline void push(CPU *c, u64 v) { wrm(c, c->r[RSP] - 8, 3, v); c->r[RSP] -= 8; }
static inline u64 pop(CPU *c) { u64 v = rdm(c, c->r[RSP], 3); c->r[RSP] += 8; return v; }

/* ---- the 0F opcodes that are not the hot ones ---- */
static const u8 *op0f(CPU *c, const u8 *p, int op, int sz)
{
    u64 a, b; u32 n, i;
    switch (op) {
    case 0x05: c->code = 0; fault(c, ST_ILL, 0, 0);              /* SYSCALL: programs go through NTDLL */
    case 0x0B: fault(c, ST_ILL, 0, 0);
    case 0x0D: case 0x18: case 0x19: case 0x1A: case 0x1B: case 0x1C: case 0x1D: case 0x1E: case 0x1F: return modrm(c, p, 0);    /* prefetch, NOP */
    case 0x31: { u32 lo, hi; __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi)); c->r[RAX] = lo; c->r[RDX] = hi; return p; }
    case 0xA2: { u32 o[4]; cpu_cpuid((u32)c->r[RAX], (u32)c->r[RCX], o); c->r[RAX] = o[0]; c->r[RBX] = o[1]; c->r[RCX] = o[2]; c->r[RDX] = o[3]; return p; }
    case 0xA0: push(c, 0x53); return p;  case 0xA8: push(c, 0x2B); return p;
    case 0xA1: case 0xA9: pop(c); return p;
    case 0xA3: case 0xAB: case 0xB3: case 0xBB:                  /* bt bts btr btc r/m,r */
        p = modrm(c, p, 0); b = rdr(c, c->reg, sz); if (c->mod != 3) c->ea += (sx(b, sz) >> (3 + sz)) << sz;
        goto bits;
    case 0xBA:
        p = modrm(c, p, 1); b = *p++; op = 0xA3 + ((c->reg & 3) << 3); if (!(c->reg & 4)) fault(c, ST_ILL, 0, 0);
    bits:
        n = (u32)b & ((8 << sz) - 1);
        a = rd_rm(c, sz); 
        if (op == 0xAB) RMW(sz, o, (a = o) | 1ull << n); else if (op == 0xB3) RMW(sz, o, (a = o) & ~(1ull << n)); else if (op == 0xBB) RMW(sz, o, (a = o) ^ 1ull << n);
        setf(c, (flags(c) & ~F_C) | (u32)((a >> n) & 1)); return p;
    case 0xA4: case 0xA5: case 0xAC: case 0xAD: {                /* shld shrd */
        int bits = 8 << sz, cf; u64 r, s;
        p = modrm(c, p, !(op & 1)); n = (op & 1 ? (u32)c->r[RCX] : *p++) & (sz == 3 ? 63 : 31);
        if (!n) { if (sz == 2 && c->mod == 3) c->r[c->rm] = (u32)c->r[c->rm]; return p; }
        a = rd_rm(c, sz); s = rdr(c, c->reg, sz);
        if (n > (u32)bits) n &= bits - 1;                        /* 16 bits: undefined */
        if (op < 0xA8) { cf = (a >> (bits - n)) & 1; r = zx(a << n | s >> (bits - n), sz); }
        else { cf = (a >> (n - 1)) & 1; r = zx(a >> n | s << (bits - n), sz); }
        wr_rm(c, sz, r); setres(c, sx(r, sz), (cf ? F_C : 0) | (((r ^ a) >> (bits - 1)) & 1 ? F_O : 0)); return p; }
    case 0xAE:
        p = modrm(c, p, 0);
        if (c->mod == 3) { if (c->reg >= 5 && !c->rep) return p; fault(c, ST_ILL, 0, 0); }       /* lfence mfence sfence */
        switch (c->reg & 7) {
        case 0: { u8 *d = H(c, c->ea, 1); fx_save(c, d); return p; }
        case 1: { u8 *d = H(c, c->ea, 0); fx_restore(c, d); return p; }
        case 2: n = rd32(c, c->ea); if (n & 0xffff0000u) fault(c, ST_AV, 0, ~0ull); c->mxcsr = n; set_round(c); return p;
        case 3: wrm(c, c->ea, 2, c->mxcsr); return p;
        case 7: return p;                                        /* clflush */
        }
        fault(c, ST_ILL, 0, 0);
    case 0xB0: case 0xB1: {                                      /* cmpxchg */
        u64 old, acc; if (op == 0xB0) sz = 0;
        p = modrm(c, p, 0); acc = zx(c->r[RAX], sz); b = rdr(c, c->reg, sz);
        if (c->mod == 3) { old = rdr(c, c->rm, sz); if (old == acc) wrr(c, c->rm, sz, b); }      /* unequal: the register keeps its upper half (measured) */
        else { old = acc; cas(c, c->ea, sz, &old, b); }
        alu(c, 7, acc, old, sz, 0); if (old != acc) { u32 x = c->rex; c->rex = 0x40; wrr(c, RAX, sz, old); c->rex = x; } return p; }
    case 0xC0: case 0xC1: {                                      /* xadd */
        u64 old = 0; if (op == 0xC0) sz = 0;
        p = modrm(c, p, 0); b = rdr(c, c->reg, sz);
        if (c->mod == 3) { old = rdr(c, c->rm, sz); a = alu(c, 0, old, b, sz, 0); wrr(c, c->reg, sz, old); wrr(c, c->rm, sz, a); }
        else { c->lock = 1; RMW(sz, o, alu(c, 0, old = o, b, sz, 0)); wrr(c, c->reg, sz, old); }
        return p; }
    case 0xC7:
        p = modrm(c, p, 0);
        if ((c->reg & 7) != 1 || c->mod == 3) fault(c, ST_ILL, 0, 0);
        if (c->rex & 8) {
            u64 *d, lo, hi; int k = 0, eq; if (c->ea & 15) fault(c, ST_AV, 0, ~0ull);
            d = (u64*)H(c, c->ea, 1); *(volatile u64*)d;
            while (__sync_lock_test_and_set(&big_lock, 1)) if (++k > 50) r64_yield();
            lo = d[0]; hi = d[1]; eq = lo == c->r[RAX] && hi == c->r[RDX];
            if (eq) { u64 o1 = lo; /* write-protected memory: fault before the lock would stay held */ if (cas64(d, &o1, c->r[RBX])) { __sync_synchronize(); d[1] = c->r[RCX]; } else { eq = 0; lo = o1; } }
            __sync_lock_release(&big_lock);
            if (!eq) { c->r[RAX] = lo; c->r[RDX] = hi; }
            setf(c, (flags(c) & ~F_Z) | (eq ? F_Z : 0));
        } else {
            u64 o = (u64)(u32)c->r[RDX] << 32 | (u32)c->r[RAX], w = o; int eq = cas(c, c->ea, 3, &o, (u64)(u32)c->r[RCX] << 32 | (u32)c->r[RBX]); (void)w;
            if (!eq) { c->r[RAX] = (u32)o; c->r[RDX] = (u32)(o >> 32); }
            setf(c, (flags(c) & ~F_Z) | (eq ? F_Z : 0));
        }
        return p;
    case 0xB8: if (c->rep != 0xF3) fault(c, ST_ILL, 0, 0);       /* popcnt */
        p = modrm(c, p, 0); a = rd_rm(c, sz); for (n = 0; a; a &= a - 1) n++; wrr(c, c->reg, sz, n); setf(c, n ? 0 : F_Z); return p;
    case 0xBC: case 0xBD:
        p = modrm(c, p, 0); a = rd_rm(c, sz);
        if (!a) { setf(c, F_Z | F_P); return p; }                 /* the register stays as it is (measured) */
        if (op == 0xBC) n = (u32)a ? (u32)__builtin_ctz((u32)a) : 32 + (u32)__builtin_ctz((u32)(a >> 32));
        else n = (u32)(a >> 32) ? 63 - (u32)__builtin_clz((u32)(a >> 32)) : 31 - (u32)__builtin_clz((u32)a);
        wrr(c, c->reg, sz, n); setf(c, 0); return p;
    case 0xC3: p = modrm(c, p, 0); if (c->mod == 3) fault(c, ST_ILL, 0, 0); wrm(c, c->ea, sz, c->r[c->reg]); return p;      /* movnti */
    case 0xC8: case 0xC9: case 0xCA: case 0xCB: case 0xCC: case 0xCD: case 0xCE: case 0xCF:
        i = (op & 7) | ((c->rex & 1) << 3);
        if (sz == 3) c->r[i] = __builtin_bswap64(c->r[i]); else c->r[i] = __builtin_bswap32((u32)c->r[i]);
        return p;
    case 0x01: fault(c, ST_ILL, 0, 0);                           /* xgetbv: CPUID does not offer it */
    case 0x06: case 0x08: case 0x09: case 0x20: case 0x21: case 0x22: case 0x23: case 0x30: case 0x32: case 0x35: case 0x33: fault(c, ST_PRIV, 0, 0);
    }
    return sse_op(c, p, op);
}

static void runs(CPU *c, u32 p) { u32 g = r64_xgen; if (!r64_canrun(p, &c->xlo, &c->xn)) { c->pc = 0; c->xn = 0; fault(c, ST_AV, 8, c->rip); } c->xgen = g; }
static int run_loop(CPU *c)
{
    const u8 *p, *q; int op, sz; u64 a, b; u32 n;
    (void)q;
jumped:                                                          /* c->rip has a new value */
    p = H(c, c->rip, 8); c->delta = c->rip - (u32)p; if ((u32)p - c->xlo >= c->xn || c->xgen != r64_xgen) runs(c, (u32)p);
next:
    c->pc = p; c->rex = 0; *(u32*)&c->rep = 0;                   /* rep o16 lock seg */
    c->a32 = 0;
again:
    op = *p++;
    switch (op) {
    case 0x26: case 0x2E: case 0x36: case 0x3E: c->rex = 0; goto again;
    case 0x64: case 0x65: c->seg = op; c->rex = 0; goto again;
    case 0x66: c->o16 = 1; c->rex = 0; goto again;
    case 0x67: c->a32 = 1; c->rex = 0; goto again;
    case 0xF0: c->lock = 1; c->rex = 0; goto again;
    case 0xF2: case 0xF3: c->rep = op; c->rex = 0; goto again;
    case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47:
    case 0x48: case 0x49: case 0x4A: case 0x4B: case 0x4C: case 0x4D: case 0x4E: case 0x4F: c->rex = op; goto again;
    default: break;
    }
#define SZ (c->rex & 8 ? 3 : c->o16 ? 1 : 2)
#define SZB (op & 1 ? SZ : 0)
#define IMMLEN(s) ((s) == 0 ? 1 : (s) == 1 ? 2 : 4)
#define IMM(s, v) do { if ((s) == 0) v = (s64)(s8)*p++; else if ((s) == 1) { v = (s64)*(s16*)p; p += 2; } else { v = (s64)*(s32*)p; p += 4; } } while (0)
    switch (op) {
#define ALUROW(base, k) \
    case base: case base + 1: sz = SZB; p = modrm(c, p, 0); b = rdr(c, c->reg, sz); n = k == 2 || k == 3 ? get_cf(c) : 0; \
        if (k == 7) alu(c, 7, rd_rm(c, sz), b, sz, 0); \
        else { if ((k == 2 || k == 3) && c->mod != 3) wprobe(c, c->ea); RMW(sz, x, alu(c, k, x, b, sz, n)); } goto next; \
    case base + 2: case base + 3: sz = SZB; p = modrm(c, p, 0); n = k == 2 || k == 3 ? get_cf(c) : 0; a = rd_rm(c, sz); a = alu(c, k, rdr(c, c->reg, sz), a, sz, n); if (k != 7) wrr(c, c->reg, sz, a); goto next; \
    case base + 4: case base + 5: sz = SZB; IMM(sz, b); n = k == 2 || k == 3 ? get_cf(c) : 0; c->rex |= 0x40; a = alu(c, k, rdr(c, 0, sz), b, sz, n); if (k != 7) wrr(c, 0, sz, a); goto next;
    ALUROW(0x00, 0) ALUROW(0x08, 1) ALUROW(0x10, 2) ALUROW(0x18, 3) ALUROW(0x20, 4) ALUROW(0x28, 5) ALUROW(0x30, 6) ALUROW(0x38, 7)
    case 0x80: case 0x81: case 0x83:
        sz = SZB; { int is = op == 0x81 ? sz : 0; int k; p = modrm(c, p, IMMLEN(is)); IMM(is, b); k = c->reg & 7; n = k == 2 || k == 3 ? get_cf(c) : 0;
            if (k == 7) alu(c, 7, rd_rm(c, sz), b, sz, 0); else { if ((k == 2 || k == 3) && c->mod != 3) wprobe(c, c->ea); RMW(sz, x, alu(c, k, x, b, sz, n)); } }
        goto next;
    case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57:
        n = (op & 7) | ((c->rex & 1) << 3); if (c->o16) { wrm(c, c->r[RSP] - 2, 1, c->r[n]); c->r[RSP] -= 2; } else push(c, c->r[n]); goto next;
    case 0x58: case 0x59: case 0x5A: case 0x5B: case 0x5C: case 0x5D: case 0x5E: case 0x5F:
        n = (op & 7) | ((c->rex & 1) << 3); if (c->o16) { a = rdm(c, c->r[RSP], 1); c->r[RSP] += 2; wrr(c, n, 1, a); } else { a = pop(c); c->r[n] = a; } goto next;
    case 0x63: sz = SZ; p = modrm(c, p, 0); wrr(c, c->reg, sz, sx(rd_rm(c, 2), 2)); goto next;
    case 0x68: a = (s64)*(s32*)p; p += 4; push(c, a); goto next;
    case 0x6A: a = (s64)(s8)*p++; push(c, a); goto next;
    case 0x69: case 0x6B: {
        u64 lo, hi; int is = op == 0x69 ? 2 : 0; sz = SZ; if (is && sz == 1) is = 1;
        p = modrm(c, p, IMMLEN(is)); IMM(is, b); a = rd_rm(c, sz);
    imul2:
        if (sz == 3) { imul64(a, b, &lo, &hi); c->r[c->reg] = lo; setres(c, (s64)lo, (s64)hi != (s64)lo >> 63 ? F_C | F_O : 0); }
        else { s64 r = (s64)(s32)sx(a, sz) * (s32)sx(b, sz); wrr(c, c->reg, sz, r); setres(c, sx(r, sz), r != sx(r, sz) ? F_C | F_O : 0); }
        goto next; }
    case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
    case 0x78: case 0x79: case 0x7A: case 0x7B: case 0x7C: case 0x7D: case 0x7E: case 0x7F:
        if (cond(c, op & 15)) p += 1 + (s8)*p; else p++; goto next;
    case 0x84: case 0x85: sz = SZB; p = modrm(c, p, 0); alu(c, 4, rd_rm(c, sz), rdr(c, c->reg, sz), sz, 0); goto next;
    case 0x86: case 0x87: sz = SZB; p = modrm(c, p, 0); b = rdr(c, c->reg, sz);
        if (c->mod == 3) { a = rdr(c, c->rm, sz); wrr(c, c->rm, sz, b); } else { a = rdm(c, c->ea, sz); while (!cas(c, c->ea, sz, &a, b)) ; }
        wrr(c, c->reg, sz, a); goto next;
    case 0x88: case 0x89: sz = SZB; p = modrm(c, p, 0); wr_rm(c, sz, rdr(c, c->reg, sz)); goto next;
    case 0x8A: case 0x8B: sz = SZB; p = modrm(c, p, 0); wrr(c, c->reg, sz, rd_rm(c, sz)); goto next;
    case 0x8C: p = modrm(c, p, 0); { static const u16 sel[8] = { 0x2B, 0x33, 0x2B, 0x2B, 0x53, 0x2B, 0, 0 }; if (c->mod == 3) wrr(c, c->rm, SZ, sel[c->reg & 7]); else wrm(c, c->ea, 1, sel[c->reg & 7]); } goto next;
    case 0x8D: { u32 s = c->seg; c->seg = 0; p = modrm(c, p, 0); (void)s; if (c->mod == 3) goto ill; wrr(c, c->reg, SZ, c->ea); goto next; }
    case 0x8E: p = modrm(c, p, 0); rd_rm(c, 1); goto next;
    case 0x8F: { u64 sp0 = c->r[RSP]; a = rdm(c, sp0, 3); c->r[RSP] = sp0 + 8; p = modrm(c, p, 0); c->r[RSP] = sp0; if (c->mod != 3) { wrm(c, c->ea, 3, a); c->r[RSP] = sp0 + 8; } else { c->r[RSP] = sp0 + 8; c->r[c->rm] = a; } goto next; }
    case 0x90: if (!(c->rex & 1)) { if (c->rep == 0xF3 && ++c->budget > 64) { c->budget = 0; r64_yield(); } goto next; }
    case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97:
        sz = SZ; n = (op & 7) | ((c->rex & 1) << 3); a = rdr(c, n, sz); b = rdr(c, 0, sz); wrr(c, n, sz, b); wrr(c, 0, sz, a); goto next;
    case 0x98: sz = SZ; wrr(c, RAX, sz, sx(c->r[RAX], sz - 1)); goto next;
    case 0x99: sz = SZ; wrr(c, RDX, sz, sx(c->r[RAX], sz) < 0 ? ~0ull : 0); goto next;
    case 0x9B: goto next;
    case 0x9C: push(c, cpu_getflags(c) & ~0ull); goto next;
    case 0x9D: a = pop(c); cpu_setflags(c, (u32)a); if ((u32)a & 0x100) { c->rip = (u32)p + c->delta; c->pc = 0; fault(c, ST_STEP, 0, 0); } goto next;
    case 0x9E: setf(c, (flags(c) & F_O) | (((u32)c->r[RAX] >> 8) & (F_C | F_P | F_A | F_Z | F_S))); goto next;
    case 0x9F: ((u8*)&c->r[RAX])[1] = (u8)((flags(c) & 0xD5) | 2); goto next;
    case 0xA0: case 0xA1: case 0xA2: case 0xA3:
        sz = SZB; if (c->a32) { a = *(u32*)p; p += 4; } else { a = *(u64*)p; p += 8; } a += segbase(c); c->rex |= 0x40;
        if (op < 0xA2) wrr(c, RAX, sz, rdm(c, a, sz)); else wrm(c, a, sz, rdr(c, RAX, sz)); goto next;
    case 0xA4: case 0xA5: case 0xA6: case 0xA7: case 0xAA: case 0xAB: case 0xAC: case 0xAD: case 0xAE: case 0xAF: string_op(c, op & ~1, SZB); goto next;
    case 0xA8: case 0xA9: sz = SZB; IMM(sz, b); alu(c, 4, c->r[RAX], b, sz, 0); goto next;
    case 0xB0: case 0xB1: case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: case 0xB7: wrr(c, (op & 7) | ((c->rex & 1) << 3), 0, *p++); goto next;
    case 0xB8: case 0xB9: case 0xBA: case 0xBB: case 0xBC: case 0xBD: case 0xBE: case 0xBF:
        n = (op & 7) | ((c->rex & 1) << 3); sz = SZ; if (sz == 3) { c->r[n] = *(u64*)p; p += 8; } else if (sz == 2) { c->r[n] = *(u32*)p; p += 4; } else { wrr(c, n, 1, *(u16*)p); p += 2; } goto next;
    case 0xC0: case 0xC1: sz = SZB; p = modrm(c, p, 1); n = *p++; goto shf;
    case 0xD0: case 0xD1: sz = SZB; p = modrm(c, p, 0); n = 1; goto shf;
    case 0xD2: case 0xD3: sz = SZB; p = modrm(c, p, 0); n = (u8)c->r[RCX];
    shf: a = rd_rm(c, sz); a = shift(c, c->reg & 7, a, n, sz); wr_rm(c, sz, a); goto next;
    case 0xC2: a = pop(c); c->r[RSP] += *(u16*)p; c->rip = a; goto jumped;
    case 0xC3: c->rip = pop(c); goto jumped;
    case 0xC6: case 0xC7: sz = SZB; p = modrm(c, p, IMMLEN(sz)); IMM(sz, b); wr_rm(c, sz, b); goto next;
    case 0xC8: { u32 fr = *(u16*)p; if (p[2]) goto ill; p += 3; push(c, c->r[RBP]); c->r[RBP] = c->r[RSP]; c->r[RSP] -= fr; goto next; }
    case 0xC9: a = rdm(c, c->r[RBP], 3); c->r[RSP] = c->r[RBP] + 8; c->r[RBP] = a; goto next;
    case 0xCC: c->rip = (u32)c->pc + c->delta; c->pc = 0; fault(c, ST_BP, 0, 0);
    case 0xCD: n = *p++; if (n == 0x2E) { c->rip = (u32)p + c->delta; return EV_CALL; }
        if (n == 3) { c->rip = (u32)c->pc + c->delta; c->pc = 0; fault(c, ST_BP, 0, 0); }
        if (n == 0x29) fault(c, 0xC0000409u, c->r[RCX], 0);      /* __fastfail */
        if (n == 0x2C) fault(c, 0xC0000420u, 0, 0);              /* assertion */
        fault(c, ST_AV, 0, ~0ull);
    case 0xD7: a = c->r[RBX] + (u8)c->r[RAX]; if (c->a32) a = (u32)a; *(u8*)&c->r[RAX] = (u8)rdm(c, a + segbase(c), 0); goto next;
    case 0xD8: case 0xD9: case 0xDA: case 0xDB: case 0xDC: case 0xDD: case 0xDE: case 0xDF: p = x87_op(c, p, op); goto next;
    case 0xE0: case 0xE1: case 0xE2: a = c->r[RCX] - 1; if (c->a32) a = (u32)a; c->r[RCX] = a;
        if (a && (op == 0xE2 || cond(c, 4) == (op == 0xE1))) p += 1 + (s8)*p; else p++; goto next;
    case 0xE3: a = c->a32 ? (u32)c->r[RCX] : c->r[RCX]; if (!a) p += 1 + (s8)*p; else p++; goto next;
    case 0xE8: n = *(u32*)p; p += 4; push(c, (u32)p + c->delta); p += (s32)n; goto next;
    case 0xE9: n = *(u32*)p; p += 4 + (s32)n; goto next;
    case 0xEB: p += 1 + (s8)*p; goto next;
    case 0xF4: case 0xFA: case 0xFB: case 0xE4: case 0xE5: case 0xE6: case 0xE7: case 0xEC: case 0xED: case 0xEE: case 0xEF: case 0x6C: case 0x6D: case 0x6E: case 0x6F: fault(c, ST_PRIV, 0, 0);
    case 0xF5: setf(c, flags(c) ^ F_C); goto next;
    case 0xF8: setf(c, flags(c) & ~F_C); goto next;
    case 0xF9: setf(c, flags(c) | F_C); goto next;
    case 0xFC: c->df = 0; goto next;
    case 0xFD: c->df = 1; goto next;
    case 0xF6: case 0xF7: {
        u64 lo, hi, q1, r1; sz = SZB;
        p = modrm(c, p, 0);
        if ((c->reg & 7) < 2) { /* the immediate follows: a rip-relative address counts from behind it */
            int il = IMMLEN(sz); if (c->mod == 0 && (c->rm & 7) == 5) c->ea += il;
            IMM(sz, b); alu(c, 4, rd_rm(c, sz), b, sz, 0); goto next; }
        switch (c->reg & 7) {
        case 2: RMW(sz, x, ~x); goto next;
        case 3: RMW(sz, x, alu(c, 5, 0, x, sz, 0)); goto next;
        case 4: case 5:
            a = rd_rm(c, sz);
            if (sz == 3) { if (c->reg & 1) imul64(c->r[RAX], a, &lo, &hi); else mul64(c->r[RAX], a, &lo, &hi); c->r[RAX] = lo; c->r[RDX] = hi;
                setres(c, (s64)lo, (c->reg & 1 ? hi != (u64)((s64)lo >> 63) : hi != 0) ? F_C | F_O : 0); goto next; }
            if (c->reg & 1) { s64 r = (s64)(s32)sx(c->r[RAX], sz) * (s32)sx(a, sz); lo = r; n = r != sx(r, sz); }
            else { lo = (u64)(u32)zx(c->r[RAX], sz) * (u32)a; n = (lo >> (8 << sz)) != 0; }
            if (sz == 0) *(u16*)&c->r[RAX] = (u16)lo; else { wrr(c, RAX, sz, lo); wrr(c, RDX, sz, lo >> (8 << sz)); }
            setres(c, sx(lo, sz), n ? F_C | F_O : 0); goto next;
        case 6:
            a = rd_rm(c, sz); if (!a) fault(c, ST_DIV0, 0, 0);
            if (sz == 3) { if (!div128(c->r[RDX], c->r[RAX], a, &q1, &r1)) fault(c, ST_IOVF, 0, 0); c->r[RAX] = q1; c->r[RDX] = r1; goto next; }
            b = sz == 0 ? (u16)c->r[RAX] : (u64)(u32)zx(c->r[RDX], sz) << (8 << sz) | zx(c->r[RAX], sz);
            if (!div128(0, b, a, &q1, &r1) || q1 >> (8 << sz)) fault(c, ST_IOVF, 0, 0);
            goto divout;
        default: {
            s64 sa, sb; int n1, n2;
            a = rd_rm(c, sz); if (!a) fault(c, ST_DIV0, 0, 0);
            if (sz == 3) { lo = c->r[RAX]; hi = c->r[RDX]; n1 = (s64)hi < 0; n2 = (s64)a < 0; if (n1) { lo = -lo; hi = ~hi + !lo; } if (n2) a = -a;
                if (!div128(hi, lo, a, &q1, &r1)) fault(c, ST_IOVF, 0, 0);
                if (n1 != n2) { if (q1 > 1ull << 63) fault(c, ST_IOVF, 0, 0); q1 = -q1; } else if (q1 >> 63) fault(c, ST_IOVF, 0, 0);
                c->r[RAX] = q1; c->r[RDX] = n1 ? -r1 : r1; goto next; }
            sa = sz == 0 ? (s64)(s16)c->r[RAX] : sz == 1 ? (s64)(s32)((u32)(u16)c->r[RDX] << 16 | (u16)c->r[RAX]) : (s64)((u64)(u32)c->r[RDX] << 32 | (u32)c->r[RAX]);
            sb = sx(a, sz); n1 = sa < 0; n2 = sb < 0; if (!div128(0, n1 ? -(u64)sa : (u64)sa, n2 ? -(u64)sb : (u64)sb, &q1, &r1)) fault(c, ST_IOVF, 0, 0);
            if (n1 != n2) q1 = -q1;
            if (n1) r1 = -r1;
            if ((s64)q1 != sx(q1, sz) || (q1 && ((s64)q1 < 0) != (n1 != n2))) fault(c, ST_IOVF, 0, 0); }
        divout:
            if (sz == 0) *(u16*)&c->r[RAX] = (u16)((u8)q1 | (u8)r1 << 8); else { wrr(c, RAX, sz, q1); wrr(c, RDX, sz, r1); } goto next;
        } }
    case 0xFE: case 0xFF:
        sz = SZB; p = modrm(c, p, 0);
        switch (c->reg & 7) {
        case 0: case 1: { int k = c->reg & 1 ? 5 : 0, cf = get_cf(c); RMW(sz, x, alu(c, k, x, 1, sz, 0)); setres(c, c->cc_r, (flags(c) & ~F_C) | cf); goto next; }
        case 2: if (!(op & 1)) break; a = rd_rm(c, 3); push(c, (u32)p + c->delta); c->rip = a; goto jumped;
        case 4: if (!(op & 1)) break; c->rip = rd_rm(c, 3); goto jumped;
        case 6: if (!(op & 1)) break; a = rd_rm(c, 3); push(c, a); goto next;
        }
        goto ill;
    case 0x0F:
        op = *p++;
        if (op == 0x05) { c->rip = (u32)p + c->delta; return EV_CALL; }      /* SYSCALL: a function of NTDLL */
        if (op == 0x1F) { p = modrm(c, p, 0); goto next; }
        if ((op & 0xF0) == 0x80) { n = *(u32*)p; p += 4; if (cond(c, op & 15)) p += (s32)n; goto next; }
        if ((op & 0xF0) == 0x40) { sz = SZ; p = modrm(c, p, 0); a = rd_rm(c, sz); if (cond(c, op & 15)) wrr(c, c->reg, sz, a); else if (sz == 2) c->r[c->reg] = (u32)c->r[c->reg]; goto next; }
        if ((op & 0xF0) == 0x90) { p = modrm(c, p, 0); wr_rm(c, 0, cond(c, op & 15)); goto next; }
        if ((op & 0xF6) == 0xB6) { sz = SZ; p = modrm(c, p, 0); if (op < 0xB8) wrr(c, c->reg, sz, rd_rm(c, op & 1)); else wrr(c, c->reg, sz, sx(rd_rm(c, op & 1), op & 1)); goto next; }
        if (op == 0xAF) { u64 lo, hi; sz = SZ; p = modrm(c, p, 0); a = rd_rm(c, sz); b = rdr(c, c->reg, sz);
            if (sz == 3) { imul64(a, b, &lo, &hi); c->r[c->reg] = lo; setres(c, (s64)lo, (s64)hi != (s64)lo >> 63 ? F_C | F_O : 0); goto next; }
            goto imul2; }
        p = op0f(c, p, op, SZ); goto next;
    default: break;
    }
ill:
    fault(c, ST_ILL, 0, 0);
}

int NOINL cpu_run(CPU *volatile cc)
{
    CPU *c = cc; int ev; u32 cw; void *old;
    __asm__ __volatile__("fnstcw %0" : "=m"(cw));
    /* our frame in the thread's chain of exception handlers */
    __asm__ __volatile__("movl %%fs:0,%0" : "=r"(old));
    c->seh[0] = old; c->seh[1] = (void*)seh_handler; c->seh[2] = c;
    if (__builtin_setjmp(c->jb)) {
        c = cc; if (c->pc) c->rip = (u32)c->pc + c->delta;
        ev = EV_FAULT;
    } else {
        /* Windows wants the frames of the chain on the stack: so the CPU structure lives there or the frame is copied */
        void *volatile fr[3]; fr[0] = old; fr[1] = (void*)seh_handler; fr[2] = c;
        __asm__ __volatile__("movl %0,%%fs:0" : : "r"(fr));
        cpu_setflags(c, (u32)c->rflags); set_round(c); c->ev = 0; c->pc = 0;
        ev = run_loop(c);
        c->ev = ev;
        (void)fr[0];
    }
    __asm__ __volatile__("movl %0,%%fs:0" : : "r"(old));
    __asm__ __volatile__("fldcw %0" : : "m"(cw));
    c->rflags = cpu_getflags(c);
    return ev;
}
void cpu_init(CPU *c, u8 *stub)
{
    u32 i; for (i = 0; i < sizeof *c; i++) ((u8*)c)[i] = 0;
    c->stub = stub; c->mxcsr = 0x1F80; c->rflags = 0x202; c->fpu[0] = 0xFFFF027F; c->fpu[1] = 0xFFFF0000; c->fpu[2] = 0xFFFFFFFF;
}
