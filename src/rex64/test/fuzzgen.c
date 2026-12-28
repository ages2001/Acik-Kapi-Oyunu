/* RetroExtender - REX64: test vectors for the interpreter, made by a real x64 processor (Linux host)
   by the Retro Driver Consortium (initial development: ages2001), GPL-2.0 
   fuzzgen N SEED OUT : random operands for every instruction form of the table; fuzzchk.exe runs them through r64cpu.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <signal.h>
#include <setjmp.h>
#include <stdint.h>
#include "fuzz.h"
#define C 1u
#define P 4u
#define A 0x10u
#define Z 0x40u
#define S 0x80u
#define O 0x800u
#define ALL (C|P|A|Z|S|O)
/* flags of a form: 1 = modrm; 2 = register form only; 4 = memory form only; 8 = REX.W allowed; 0x10 = 66 allowed (operand size); 0x20: 8 bit;
   0x100.. immediates: 0x100 ib, 0x200 iz ; 0x400 opcode + register ; 0x800 xmm floats ; 0x1000 reg field fixed (in bits 16..18) ; 0x2000 16 byte aligned memory ; 0x4000 needs REX.W ; 0x8000 LOCK may be there (memory) ; 0x80000 exclude approx */
typedef struct { const char *hex; unsigned k, undef; } FORM;
#define R(n) (0x1000 | (n) << 16)
static const FORM F[] = {
#define ALU(b) {b "0", 0x8021, 0},
 {"00",0x8021,0},{"01",0x8019,0},{"02",0x21,0},{"03",0x19,0},{"04",0x120,0},{"05",0x218,0},
 {"08",0x8021,A},{"09",0x8019,A},{"0A",0x21,A},{"0B",0x19,A},{"0C",0x120,A},{"0D",0x218,A},
 {"10",0x8021,0},{"11",0x8019,0},{"12",0x21,0},{"13",0x19,0},{"14",0x120,0},{"15",0x218,0},
 {"18",0x8021,0},{"19",0x8019,0},{"1A",0x21,0},{"1B",0x19,0},{"1C",0x120,0},{"1D",0x218,0},
 {"20",0x8021,A},{"21",0x8019,A},{"22",0x21,A},{"23",0x19,A},{"24",0x120,A},{"25",0x218,A},
 {"28",0x8021,0},{"29",0x8019,0},{"2A",0x21,0},{"2B",0x19,0},{"2C",0x120,0},{"2D",0x218,0},
 {"30",0x8021,A},{"31",0x8019,A},{"32",0x21,A},{"33",0x19,A},{"34",0x120,A},{"35",0x218,A},
 {"38",0x21,0},{"39",0x19,0},{"3A",0x21,0},{"3B",0x19,0},{"3C",0x120,0},{"3D",0x218,0},
#define G1(n,u) {"80",0x8121|R(n),u},{"81",0x8219|R(n),u},{"83",0x8119|R(n),u}
 G1(0,0),G1(1,A),G1(2,0),G1(3,0),G1(4,A),G1(5,0),G1(6,A),{"80",0x121|R(7),0},{"81",0x219|R(7),0},{"83",0x119|R(7),0},
 {"63",0x4009,0},{"69",0x219,S|Z|A|P},{"6B",0x119,S|Z|A|P},{"84",0x21,A},{"85",0x19,A},{"86",0x21,0},{"87",0x19,0},{"88",0x21,0},{"89",0x19,0},{"8A",0x21,0},{"8B",0x19,0},
 {"8D",0x1D,0},{"90",0x418,0},{"98",0x18,0},{"99",0x18,0},{"9E",0,0},{"9F",0,0},{"A8",0x120,A},{"A9",0x218,A},{"B0",0x520,0},{"B8",0x600,0},
#define G2(n,u) {"C0",0x121|R(n),u},{"C1",0x119|R(n),u},{"D0",0x21|R(n),0|(u&A)},{"D1",0x19|R(n),0|(u&A)},{"D2",0x21|R(n),u},{"D3",0x19|R(n),u}
 G2(0,O),G2(1,O),G2(2,O),G2(3,O),G2(4,O|A|C),G2(5,O|A|C),G2(7,O|A|C),
 {"C6",0x121|R(0),0},{"C7",0x219|R(0),0},{"D7",0x40000000,0},{"F5",0,0},{"F8",0,0},{"F9",0,0},
 {"F6",0x121|R(0),A},{"F7",0x219|R(0),A},{"F6",0x8021|R(2),0},{"F7",0x8019|R(2),0},{"F6",0x8021|R(3),0},{"F7",0x8019|R(3),0},
 {"F6",0x21|R(4),S|Z|A|P},{"F7",0x19|R(4),S|Z|A|P},{"F6",0x21|R(5),S|Z|A|P},{"F7",0x19|R(5),S|Z|A|P},
 {"F6",0x21|R(6),ALL},{"F7",0x19|R(6),ALL},{"F6",0x21|R(7),ALL},{"F7",0x19|R(7),ALL},
 {"F7",0x20000009|R(6),ALL},{"F7",0x20000009|R(7),ALL},
 {"FE",0x8021|R(0),0},{"FF",0x8019|R(0),0},{"FE",0x8021|R(1),0},{"FF",0x8019|R(1),0},
 {"0F40",0x19,0},{"0F41",0x19,0},{"0F42",0x19,0},{"0F44",0x19,0},{"0F46",0x19,0},{"0F47",0x19,0},{"0F48",0x19,0},{"0F4A",0x19,0},{"0F4C",0x19,0},{"0F4D",0x19,0},{"0F4E",0x19,0},{"0F4F",0x19,0},
 {"0F90",0x21,0},{"0F92",0x21,0},{"0F94",0x21,0},{"0F96",0x21,0},{"0F97",0x21,0},{"0F98",0x21,0},{"0F9A",0x21,0},{"0F9C",0x21,0},{"0F9F",0x21,0},
 {"0FA3",0x1B,ALL&~(C|Z)},{"0FAB",0x1B,ALL&~(C|Z)},{"0FB3",0x1B,ALL&~(C|Z)},{"0FBB",0x1B,ALL&~(C|Z)},{"0FBA",0x119|R(4),ALL&~(C|Z)},{"0FBA",0x8119|R(5),ALL&~(C|Z)},{"0FBA",0x8119|R(6),ALL&~(C|Z)},{"0FBA",0x8119|R(7),ALL&~(C|Z)},
 {"0FA4",0x109,A|O},{"0FA5",0x09,A|O},{"0FAC",0x109,A|O},{"0FAD",0x09,A|O},{"0FAF",0x19,S|Z|A|P},
 {"0FB0",0x8021,0},{"0FB1",0x8019,0},{"0FC0",0x8021,0},{"0FC1",0x8019,0},{"0FC7",0x800D|R(1),0},
 {"0FB6",0x19,0},{"0FB7",0x19,0},{"0FBE",0x19,0},{"0FBF",0x19,0},{"F30FB8",0x19,0},{"0FBC",0x19,ALL&~Z},{"0FBD",0x19,ALL&~Z},{"0FC8",0x408,0},{"0FC3",0x0D,0},
 {"0F38F0",0x1D,0},{"0F38F1",0x1D,0},{"F20F38F0",0x09,0},{"F20F38F1",0x09,0},
#define X4(o) {"0F" o,0x2801,0},{"660F" o,0x2801,0},{"F30F" o,0x801,0},{"F20F" o,0x801,0}
#define X2(o) {"0F" o,0x2801,0},{"660F" o,0x2801,0}
#define X1(o) {"660F" o,0x2001,0}
 X4("58"),X4("59"),X4("5C"),X4("5D"),X4("5E"),X4("5F"),X4("51"),X4("10"),X4("11"),X4("5A"),{"0F5B",0x2801,0},{"660F5B",0x2801,0},{"F30F5B",0x2801,0},{"F30FE6",0x801,0},{"660FE6",0x2801,0},{"F20FE6",0x2801,0},
 X2("54"),X2("55"),X2("56"),X2("57"),X2("14"),X2("15"),X2("28"),X2("29"),X2("2E"),X2("2F"),X2("16"),{"0F12",0x801,0},{"660F12",0x805,0},{"660F13",0x805,0},{"0F17",0x805,0},{"F30F12",0x2801,0},{"F20F12",0x801,0},{"F30F16",0x2801,0},
 {"F30F2A",0x809,0},{"F20F2A",0x809,0},{"F30F2C",0x809,0},{"F20F2C",0x809,0},{"F30F2D",0x809,0},{"F20F2D",0x809,0},{"0F50",0x803,0},{"660F50",0x803,0},
 {"0FC2",0x2901,0x100},{"660FC2",0x2901,0x100},{"F30FC2",0x901,0x100},{"F20FC2",0x901,0x100},{"0FC6",0x2901,0},{"660FC6",0x2901,0},
 {"660F7C",0x2801,0},{"F20F7C",0x2801,0},{"660F7D",0x2801,0},{"F20F7D",0x2801,0},{"660FD0",0x2801,0},{"F20FD0",0x2801,0},
 X1("60"),X1("61"),X1("62"),X1("63"),X1("64"),X1("65"),X1("66"),X1("67"),X1("68"),X1("69"),X1("6A"),X1("6B"),X1("6C"),X1("6D"),X1("74"),X1("75"),X1("76"),
 X1("D1"),X1("D2"),X1("D3"),X1("D4"),X1("D5"),X1("D8"),X1("D9"),X1("DA"),X1("DB"),X1("DC"),X1("DD"),X1("DE"),X1("DF"),X1("E0"),X1("E1"),X1("E2"),X1("E3"),X1("E4"),X1("E5"),X1("E8"),X1("E9"),X1("EA"),X1("EB"),X1("EC"),X1("ED"),X1("EE"),X1("EF"),
 X1("F1"),X1("F2"),X1("F3"),X1("F4"),X1("F5"),X1("F6"),X1("F8"),X1("F9"),X1("FA"),X1("FB"),X1("FC"),X1("FD"),X1("FE"),
 {"660F6E",0x09,0},{"660F7E",0x09,0},{"F30F7E",1,0},{"660FD6",1,0},{"660F6F",0x2001,0},{"F30F6F",1,0},{"660F7F",0x2001,0},{"F30F7F",1,0},{"F20FF0",5,0},
 {"660F70",0x2101,0},{"F30F70",0x2101,0},{"F20F70",0x2101,0},{"660FC4",0x101,0},{"660FC5",0x103,0},{"660FD7",3,0},
 {"660F71",0x103|R(2),0x200},{"660F71",0x103|R(4),0x200},{"660F71",0x103|R(6),0x200},{"660F72",0x103|R(2),0x200},{"660F72",0x103|R(4),0x200},{"660F72",0x103|R(6),0x200},{"660F73",0x103|R(2),0x200},{"660F73",0x103|R(6),0x200},{"660F73",0x103|R(3),0x200},{"660F73",0x103|R(7),0x200},
#define T38(o) {"660F38" o,0x2001,0}
 T38("00"),T38("01"),T38("02"),T38("03"),T38("04"),T38("05"),T38("06"),T38("07"),T38("08"),T38("09"),T38("0A"),T38("0B"),T38("10"),T38("14"),T38("15"),T38("17"),T38("1C"),T38("1D"),T38("1E"),
 T38("20"),T38("21"),T38("22"),T38("23"),T38("24"),T38("25"),T38("28"),T38("29"),T38("2B"),T38("30"),T38("31"),T38("32"),T38("33"),T38("34"),T38("35"),T38("37"),T38("38"),T38("39"),T38("3A"),T38("3B"),T38("3C"),T38("3D"),T38("3E"),T38("3F"),T38("40"),T38("41"),
#define T3A(o) {"660F3A" o,0x2101,0}
 {"660F3A08",0x2901,0x400},{"660F3A09",0x2901,0x400},{"660F3A0A",0x901,0x400},{"660F3A0B",0x901,0x400},T3A("0C"),T3A("0D"),T3A("0E"),T3A("0F"),
 {"660F3A14",0x101,0},{"660F3A15",0x101,0},{"660F3A16",0x109,0},{"660F3A17",0x101,0},{"660F3A20",0x101,0},{"660F3A21",0x101,0},{"660F3A22",0x109,0},{"660F3A40",0x2901,0},{"660F3A41",0x2901,0},T3A("42"),T3A("60"),T3A("61"),T3A("62"),T3A("63"),
 {"A4",0x40000008,0},{"A5",0x40000018,0},{"A6",0x40000000,0},{"A7",0x40000018,0},{"AA",0x40000000,0},{"AB",0x40000018,0},{"AC",0x40000000,0},{"AD",0x40000018,0},{"AE",0x40000000,0},{"AF",0x40000018,0},
};
static uint64_t seed = 1;
static uint64_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed * 0x2545F4914F6CDD1Dull; }
static uint64_t val(void)
{
    static const uint64_t sp[] = { 0, 1, 0x7f, 0x80, 0xff, 0x7fff, 0x8000, 0xffff, 0x7fffffff, 0x80000000, 0xffffffff, 0x100000000, 0x7fffffffffffffff, 0x8000000000000000, ~0ull, ~1ull, 0xffffffff80000000, 64, 32, 31, 63 };
    switch (rnd() % 5) { case 0: return sp[rnd() % 21]; case 1: return rnd() % 200; case 2: return (int64_t)(int32_t)rnd(); case 3: return (uint32_t)rnd(); default: return rnd(); }
}
static uint32_t fl(void) { union { float f; uint32_t u; } x; static const uint32_t sp[] = { 0, 0x80000000, 0x3f800000, 0xbf800000, 0x7f800000, 0xff800000, 0x7fc00000, 0x7fa00001, 0x4f000000, 0xcf000000, 0x3f000000, 0x3fc00000, 0x7f7fffff, 0x00800000 };
    switch (rnd() % 4) { case 0: return sp[rnd() % 14]; case 1: x.f = (int)rnd() / 1000.0f; return x.u; case 2: x.f = (int)(rnd() % 100) / 4.0f; return x.u; default: do x.u = rnd(); while (!(x.u & 0x7f800000)); return x.u; } }
static uint64_t db(void) { union { double f; uint64_t u; } x; static const uint64_t sp[] = { 0, 1ull << 63, 0x3ff0000000000000, 0xbff0000000000000, 0x7ff0000000000000, 0xfff0000000000000, 0x7ff8000000000000, 0x7ff4000000000001, 0x41e0000000000000, 0xc1e0000000000000, 0x43e0000000000000, 0x3fe0000000000000, 0x7fefffffffffffff };
    switch (rnd() % 4) { case 0: return sp[rnd() % 13]; case 1: x.f = (int64_t)rnd() / 1e12; return x.u; case 2: x.f = (int)(rnd() % 100) / 4.0; return x.u; default: do x.u = (rnd() & 0x800fffffffffffffull) | (uint64_t)(700 + rnd() % 600) << 52; while (0); return x.u; } }
static sigjmp_buf jb;
static void onsig(int s) { siglongjmp(jb, s); }
#define SAVE 0x20000000u
#define CODE 0x20010000u
static uint8_t *w;
static void b1(int v) { *w++ = v; } static void d4(uint32_t v) { memcpy(w, &v, 4); w += 4; }
static void movabs_(int r, uint32_t a, int store) { b1(0x48 | (r >> 3) << 2); b1(store ? 0x89 : 0x8B); b1(4 | (r & 7) << 3); b1(0x25); d4(a); }
static void movx(int r, uint32_t a, int store) { if (r > 7) b1(0x44); b1(0x0F); b1(store ? 0x11 : 0x10); b1(4 | (r & 7) << 3); b1(0x25); d4(a); }
int main(int ac, char **av)
{
    int n = atoi(av[1]), i, t, nf = sizeof F / sizeof *F, only = ac > 4 ? atoi(av[4]) : -1; FILE *f = fopen(av[3], "wb"); VEC *v = (VEC*)(uintptr_t)SAVE; stack_t ss; struct sigaction sa; int cnt = 0;
    seed = atoll(av[2]) * 0x9E3779B97F4A7C15ull | 1;
    mmap((void*)(uintptr_t)SAVE, 0x20000, 7, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    mmap((void*)(uintptr_t)MEMAT, 0x1000, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    ss.ss_sp = malloc(65536); ss.ss_size = 65536; ss.ss_flags = 0; sigaltstack(&ss, 0);
    memset(&sa, 0, sizeof sa); sa.sa_handler = onsig; sa.sa_flags = SA_ONSTACK | SA_NODEFER; sigaction(SIGFPE, &sa, 0); sigaction(SIGSEGV, &sa, 0); sigaction(SIGILL, &sa, 0); sigaction(SIGBUS, &sa, 0);
    for (t = 0; t < nf; t++) for (i = 0; i < n; i++) {
        const FORM *q = &F[t]; const char *h = q->hex; uint8_t in[16], *p = in; int k = q->k, W, o16, rex = 0, j, rm, reg, mod, base = -1, isw; volatile int sig = 0; int off = 0;
        if (only >= 0 && t != only) continue;
        memset(v, 0, sizeof *v); v->form = t; v->undef = q->undef & 0xfff & ~0x700;
        for (j = 0; j < 16; j++) { v->in.r[j] = val(); }
        if (k & 0x800) { int dbl = rnd() & 1; for (j = 0; j < 32; j++) v->in.x[j] = dbl ? db() : (uint64_t)fl() << 32 | fl(); for (j = 0; j < 16; j++) v->in.mem[j] = dbl ? db() : (uint64_t)fl() << 32 | fl(); }
        else { for (j = 0; j < 32; j++) v->in.x[j] = rnd() % 4 ? rnd() : rnd() % 40; for (j = 0; j < 16; j++) v->in.mem[j] = rnd() % 3 ? rnd() : val(); if (rnd() % 3 == 0) for (j = 0; j < 8; j++) v->in.mem[j] = v->in.x[2 * (rnd() % 16)]; }
        v->in.fl = (rnd() & ALL) | 0x202;
        W = (k & 8) && (rnd() & 1); if (k & 0x4000) W = 1; o16 = (k & 0x10) && !W && rnd() % 3 == 0; isw = 0;
        if (k & 0x40000000) {                                    /* string instructions, XLAT */
            static const uint8_t reps[] = { 0, 0xF3, 0xF2 };
            v->in.r[7] = MEMAT + 0x20 + rnd() % 0x20; v->in.r[6] = MEMAT + 0x20 + rnd() % 0x20; v->in.r[1] = rnd() % 5; if (*h == 'D') { v->in.r[3] = MEMAT; v->in.r[0] &= ~0x80; }
            j = rnd() % 3; if (j && *h != 'D') { if (j == 2 && (h[1] == '4' || h[1] == '5' || (h[1] >= 'A' && h[1] <= 'D'))) j = 1; *p++ = reps[j]; }
            if (rnd() % 4 == 0 && *h != 'D') v->in.fl |= 0x400;
        }
        if (o16) *p++ = 0x66;
        reg = rnd() & 15; rm = rnd() & 15; mod = 3;
        if (k & 0x1000) reg = (reg & 8 & 0) | ((k >> 16) & 7);
        if (k & 1) {
            if (!(k & 2) && ((k & 4) || rnd() % 2)) {
                mod = 1 + rnd() % 2; do rm = rnd() & 15; while ((rm & 7) == 4); base = rm;
                off = rnd() % 0x40; if ((k & 0x2000)) off &= ~15;
                v->in.r[base] = MEMAT + off + 0x10;
            } }
        if ((k & 0x8000) && mod != 3 && rnd() % 2) *p++ = 0xF0;
        while (h[0]) { int by; char z[3] = { h[0], h[1], 0 }; by = strtol(z, 0, 16);
            if (by == 0x66 || by == 0xF2 || by == 0xF3) { *p++ = by; h += 2; continue; }
            break; }
        rex = W ? 0x48 : 0; if (k & 1) { if (reg > 7) rex |= 0x44; if (rm > 7) rex |= 0x41; } else if ((k & 0x400) && rm > 7) rex |= 0x41;
        if ((k & 0x20) && rnd() % 2) rex |= 0x40;
        if (rex) *p++ = rex;
        for (; h[0]; h += 2) { char z[3] = { h[0], h[1], 0 }; *p++ = strtol(z, 0, 16); }
        if (k & 0x400) p[-1] |= rm & 7;
        if (k & 1) { *p++ = mod << 6 | (reg & 7) << 3 | (rm & 7); if (mod == 1) *p++ = 0x10; else if (mod == 2) { uint32_t dd = 0x10; memcpy(p, &dd, 4); p += 4; } }
        if (k & 0x100) { int im = rnd(); if (q->undef & 0x100) im &= 7; if (q->undef & 0x200) im = rnd() % 4 ? im & 15 : im; if (q->undef & 0x400) im &= 7; *p++ = im; }
        if (k & 0x200) { uint32_t im = (uint32_t)val(); if (o16) { memcpy(p, &im, 2); p += 2; } else { memcpy(p, &im, 4); p += 4; } }
        if (k & 0x600 && !(k & 0x200) && (k & 0x500) != 0x500 && 0) isw = 1;
        if (!strcmp(q->hex, "B8")) { /* mov r, imm32/64 */ }
        if (k & 0x20000000) { v->in.r[2] = rnd() % 4 ? rnd() >> (rnd() % 64) : val(); if (((k >> 16) & 7) == 7 && rnd() % 2) v->in.r[2] = -(int64_t)(rnd() % 1000); }
        if (((k >> 16) & 7) >= 6 && !strncmp(q->hex, "F", 1) && (k & 0x1000) && rnd() % 2) v->in.r[2] = (int64_t)v->in.r[0] >> 63;
        v->len = p - in; memcpy(v->insn, in, 16); (void)isw;
        /* code */
        w = (uint8_t*)(uintptr_t)CODE;
        b1(0x53); b1(0x55); b1(0x41); b1(0x54); b1(0x41); b1(0x55); b1(0x41); b1(0x56); b1(0x41); b1(0x57);
        movabs_(4, SAVE + 0x8000, 1); b1(0xFF); b1(0x34); b1(0x25); d4((uint32_t)(uintptr_t)&v->in.fl); b1(0x9D);
        for (j = 0; j < 16; j++) movx(j, (uint32_t)(uintptr_t)&v->in.x[2 * j], 0);
        for (j = 0; j < 16; j++) movabs_(j, (uint32_t)(uintptr_t)&v->in.r[j], 0);
        memcpy(w, in, v->len); w += v->len;
        for (j = 0; j < 16; j++) movabs_(j, (uint32_t)(uintptr_t)&v->out.r[j], 1);
        movabs_(4, SAVE + 0x8000, 0); b1(0x9C); b1(0x8F); b1(4); b1(0x25); d4((uint32_t)(uintptr_t)&v->out.fl); b1(0xFC);
        for (j = 0; j < 16; j++) movx(j, (uint32_t)(uintptr_t)&v->out.x[2 * j], 1);
        b1(0x41); b1(0x5F); b1(0x41); b1(0x5E); b1(0x41); b1(0x5D); b1(0x41); b1(0x5C); b1(0x5D); b1(0x5B); b1(0xC3);
        memcpy((void*)(uintptr_t)MEMAT, v->in.mem, 128);
        if (!(sig = sigsetjmp(jb, 1))) ((void(*)(void))(uintptr_t)CODE)();
        __asm__("cld");
        if (sig == SIGSEGV || sig == SIGILL || sig == SIGBUS) { fprintf(stderr, "form %d %s: signal %d\n", t, q->hex, sig); continue; }
        v->sig = sig; memcpy(v->out.mem, (void*)(uintptr_t)MEMAT, 128);
        fwrite(v, sizeof *v, 1, f); cnt++;
    }
    fclose(f); printf("%d vectors, %d forms\n", cnt, nf); return 0;
}
