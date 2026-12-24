#include <windows.h>
#include <stdio.h>
#include "/home/claude/wt/games/src/dx/dxfix.h"
static int bad; static void eq(const char *w, __int64 a, __int64 b) { if (a != b) { bad++; printf("%s: %08lx%08lx, wanted %08lx%08lx\n", w, (DWORD)(a >> 32), (DWORD)a, (DWORD)(b >> 32), (DWORD)b); } }
static DWORD rs = 1; static int rnd(void) { rs = rs * 1103515245UL + 12345; return (int)((rs >> 16) ^ (rs << 13)); }
int main(void)
{
    int i;
    for (i = 0; i < 200000; i++) {
        int a = rnd() >> (i & 15), b = rnd() >> (i >> 4 & 15), c = rnd() >> (i & 7), d = rnd() >> 3, s = i & 31; DWORD x = (DWORD)rnd() >> (i & 31); __int64 v = ((__int64)rnd() << 32) | (DWORD)rnd(), p = (__int64)a * b;
        eq("mulh", mulh(a, b), (int)(p >> 32)); eq("muls", (DWORD)muls(a, b, s), (DWORD)(p >> s)); eq("shiq", shiq(a, b, s), p >> s); eq("shlq", shlq(a, b, s), p << s);
        eq("cros", cros(a >> 1, b, c >> 1, d), (__int64)(a >> 1) * b - (__int64)(c >> 1) * d); eq("crss", (DWORD)crss(a >> 1, b, c >> 1, d, s), (DWORD)(((__int64)(a >> 1) * b - (__int64)(c >> 1) * d) >> s));
        eq("mulq", mulq(v, x), v * x); eq("hi32", hi32(v), (int)(v >> 32)); eq("up32", up32(a), (__int64)a << 32); eq("norm", norm(v, s), (DWORD)((v << s) >> 32));
        if (x >> 31) eq("rcp62", rcp62(x), (DWORD)((((unsigned __int64)1 << 62) - 1) / x));
        if (x) { int k = 31; while (!(x >> k)) k--; eq("bsr", bsr(x), k); }
        if (c > 65536) eq("mdiv", mdiv(a >> 1, c >> 1, c), (__int64)(a >> 1) * (c >> 1) / c);
        { __int64 w = v >> 12; eq("f2q", f2q((double)w), w); eq("q2d", (__int64)q2d(w), w); }
    }
    printf("wrong: %d\n", bad); return bad;
}
