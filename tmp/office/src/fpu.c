#include <windows.h>
#include <stdio.h>
typedef union { float f; int i; unsigned u; } fi_type;
int __attribute__((noinline)) ifl(float f) { __asm__ volatile (""); int ai, bi; double af, bf; fi_type u; af = (3 << 22) + 0.5 + (double)f; bf = (3 << 22) + 0.5 - (double)f; u.f = (float)af; ai = u.i; u.f = (float)bf; bi = u.i; return (ai - bi) >> 1; }
void __attribute__((noinline)) parts(float f, volatile float *a, volatile float *b, volatile double *c, volatile double *d) { __asm__ volatile (""); double af, bf; af = (3 << 22) + 0.5 + (double)f; bf = (3 << 22) + 0.5 - (double)f; *c = af; *d = bf; *a = (float)af; *b = (float)bf; }
int main(int ac, char **av)
{
    FILE *q = freopen(av[1], "w", stdout);
    static const unsigned short cws[] = { 0x037f, 0x027f, 0x007f, 0x003f }; int i, k; volatile float v[] = { 7.6f, 7.7f, 7.2f, -0.4f, 7.5f, 100.9f }; unsigned short o; SYSTEM_INFO s;
    GetSystemInfo(&s); printf("cpu type %lu\n", s.dwProcessorType);
    for (i = 0; i < 4; i++) {
        volatile int r[6]; volatile float a, b; volatile double c, d; unsigned short cw = cws[i], back;
        __asm__ volatile ("fnstcw %0" : "=m" (o)); __asm__ volatile ("fldcw %0" : : "m" (cw));
        for (k = 0; k < 6; k++) r[k] = ifl(v[k]);
        parts(7.6f, &a, &b, &c, &d); __asm__ volatile ("fnstcw %0" : "=m" (back));
        __asm__ volatile ("fldcw %0" : : "m" (o));
        printf("cw %04x (%04x): %d %d %d %d %d %d   parts %.1f %.1f  %.6f %.6f\n", cw, back, r[0], r[1], r[2], r[3], r[4], r[5], a, b, c, d);
    }
    printf("end\n"); fclose(stdout); (void)q; (void)ac;
    return 0;
}
