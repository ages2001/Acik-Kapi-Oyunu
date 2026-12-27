/*
 * wmath.c - C library functions that Wine's headers and musl use and MSVCRT.DLL does not have
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#include <stdarg.h>
#include <stddef.h>
double __cdecl ceil(double);
double __cdecl floor(double);
int __cdecl _vsnprintf(char *, size_t, const char *, va_list);
void *__cdecl malloc(size_t);
void __cdecl free(void *);
void *__cdecl memcpy(void *, const void *, size_t);

float __cdecl ceilf(float x) { return (float)ceil(x); }
float __cdecl floorf(float x) { return (float)floor(x); }
float __cdecl sqrtf(float x) { long double r; __asm__("fsqrt" : "=t" (r) : "0" ((long double)x)); return (float)r; }
/* the sign bits, as the C runtime of Visual C++ 2013 gives them */
int __cdecl _dsign(double x) { union { double d; unsigned long long u; } v; v.d = x; return (int)((v.u >> 48) & 0x8000); }
int __cdecl _fdsign(float x) { union { float f; unsigned u; } v; v.f = x; return (int)((v.u >> 16) & 0x8000); }
/* to the nearest whole number, by the processor's rounding mode (musl's has no version for this machine's long) */
long __cdecl lrint(double x) { long r; __asm__ __volatile__("fistpl %0" : "=m" (r) : "t" (x) : "st"); return r; }
/* the C runtime's hook for domain and range errors: nobody installs one here */
double math_error(int type, const char *name, double a, double b, double r) { (void)type; (void)name; (void)a; (void)b; return r; }

/* C99: always ended with a NUL, the result is the whole length */
int __cdecl vsnprintf(char *b, size_t n, const char *f, va_list ap)
{
    va_list a2; size_t c = 1024; int r;
    if (n) { va_copy(a2, ap); r = _vsnprintf(b, n, f, a2); va_end(a2); if (r >= 0 && (size_t)r < n) return r; b[n - 1] = 0; }
    for (;; c *= 2) {
        char *t = malloc(c);
        if (!t) return -1;
        va_copy(a2, ap); r = _vsnprintf(t, c, f, a2); va_end(a2);
        if (r >= 0 && (size_t)r < c) { if (n) { memcpy(b, t, n - 1 < (size_t)r ? n - 1 : (size_t)r); b[n - 1 < (size_t)r ? n - 1 : (size_t)r] = 0; } free(t); return r; }
        free(t);
        if (c > 0x4000000) return -1;
    }
}
int __cdecl snprintf(char *b, size_t n, const char *f, ...) { va_list ap; int r; va_start(ap, f); r = vsnprintf(b, n, f, ap); va_end(ap); return r; }
