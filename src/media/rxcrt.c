/*
 * rxcrt.c - REXMEDIA.DLL: C runtime functions FFmpeg's objects ask for and
 *           MSVCRT.DLL does not have under that name
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001.  This program is free software; you can
 * redistribute it and/or modify it under the terms of the GNU General Public
 * License version 2 as published by the Free Software Foundation.
 *
 * REXMEDIA.DLL is linked against MSVCRT.DLL's own export names (libcrt.a of
 * tools/mkwine.sh) and none of mingw-w64's libraries: those bring start-up
 * code, thread local storage and imports the oldest systems lack.  Also here:
 * FFmpeg's random numbers (its own file asks BCRYPT.DLL).
 */
#include <stdarg.h>
#include <stdint.h>
#include <time.h>
#include <windows.h>

double __cdecl atan(double); double __cdecl atan2(double, double); double __cdecl cos(double); double __cdecl sin(double); double __cdecl tan(double);
double __cdecl log(double); double __cdecl log10(double); double __cdecl exp(double); double __cdecl pow(double, double); double __cdecl sqrt(double);
double __cdecl fmod(double, double); double __cdecl ldexp(double, int); double __cdecl tanh(double);
double __cdecl sinh(double); double __cdecl cosh(double); double __cdecl asin(double); double __cdecl acos(double);

/* the float versions are macros of the headers in Microsoft's compilers, so MSVCRT.DLL (x86) has none of them */
#define F1(n) float __cdecl n##f(float x) { return (float)n(x); }
F1(atan) F1(cos) F1(sin) F1(tan) F1(log) F1(log10) F1(exp) F1(sqrt) F1(tanh) F1(sinh) F1(cosh) F1(asin) F1(acos)      /* (floorf, ceilf: src/wine/wmath.c) */
float __cdecl atan2f(float y, float x) { return (float)atan2(y, x); }
float __cdecl powf(float x, float y) { return (float)pow(x, y); }
float __cdecl fmodf(float x, float y) { return (float)fmod(x, y); }
float __cdecl ldexpf(float x, int e) { return (float)ldexp(x, e); }
double __cdecl hypot(double x, double y) { return sqrt(x * x + y * y); }
float __cdecl hypotf(float x, float y) { return (float)sqrt((double)x * x + (double)y * y); }

/* C99's way of ending the text and telling its length: src/wine/wmath.c */
int __cdecl vsnprintf(char *b, size_t n, const char *f, va_list ap);
int __cdecl __ms_vsnprintf(char *b, size_t n, const char *f, va_list ap) { return vsnprintf(b, n, f, ap); }

/* time */
struct tv { long s, us; };
int __cdecl gettimeofday(struct tv *t, void *zone)
{
    FILETIME f; ULARGE_INTEGER u;
    GetSystemTimeAsFileTime(&f); u.u.LowPart = f.dwLowDateTime; u.u.HighPart = f.dwHighDateTime;
    u.QuadPart = u.QuadPart / 10 - 11644473600000000ULL;
    t->s = (long)(u.QuadPart / 1000000); t->us = (long)(u.QuadPart % 1000000);
    return 0;
}
int __cdecl usleep(unsigned us) { Sleep((us + 999) / 1000); return 0; }

/* the names the headers of mingw-w64 give these functions; not every MSVCRT.DLL has the ones it would import for them */
static int __cdecl gm(struct tm *o, const __time32_t *t) { time_t v = *t; struct tm *r = gmtime(&v); if (!r) return 22; *o = *r; return 0; }
static int __cdecl lo(struct tm *o, const __time32_t *t) { time_t v = *t; struct tm *r = localtime(&v); if (!r) return 22; *o = *r; return 0; }
static __time32_t __cdecl mk(struct tm *t) { return (__time32_t)mktime(t); }
void *_imp___gmtime32_s = gm, *_imp___localtime32_s = lo, *_imp___mktime32 = mk;
double __cdecl strtod(const char *s, char **e);
double __cdecl __strtod(const char *s, char **e) { return strtod(s, e); }
unsigned long long __cdecl strtoull(const char *s, char **e, int base)
{
    const char *p = s; unsigned long long v = 0; int neg = 0, any = 0, d;
    while (*p == ' ' || (*p >= 9 && *p <= 13)) p++;
    if (*p == '-' || *p == '+') neg = *p++ == '-';
    if ((!base || base == 16) && p[0] == '0' && (p[1] | 32) == 'x') { p += 2; base = 16; }
    if (!base) base = *p == '0' ? 8 : 10;
    for (;; p++) {
        d = *p >= '0' && *p <= '9' ? *p - '0' : (*p | 32) >= 'a' && (*p | 32) <= 'z' ? (*p | 32) - 'a' + 10 : 99;
        if (d >= base) break;
        v = v * base + d; any = 1;
    }
    if (e) *e = (char *)(any ? p : s);
    return neg ? 0 - v : v;
}
long long __cdecl strtoll(const char *s, char **e, int base) { return (long long)strtoull(s, e, base); }
/* memory on 16-byte (and other) boundaries: Visual C++ .NET's C runtime was the first with it.  The block's
 * own address lies before it */
void *__cdecl malloc(size_t n); void __cdecl free(void *p);
static void *__cdecl amalloc(size_t n, size_t al)
{
    char *b, *p;
    if (n > ~(size_t)0 - al - sizeof(size_t) * 2 || !(b = malloc(n + al + sizeof(size_t) * 2))) return NULL;
    p = (char *)(((size_t)b + sizeof(size_t) * 2 + al - 1) & ~(al - 1));
    ((size_t *)p)[-1] = (size_t)b; ((size_t *)p)[-2] = n;
    return p;
}
static void __cdecl afree(void *p) { if (p) free((void *)((size_t *)p)[-1]); }
static void *__cdecl arealloc(void *p, size_t n, size_t al)
{
    void *q; size_t o;
    if (!p) return amalloc(n, al);
    if (!n) { afree(p); return NULL; }
    if (!(q = amalloc(n, al))) return NULL;
    o = ((size_t *)p)[-2]; memcpy(q, p, o < n ? o : n); afree(p);
    return q;
}
void *_imp___aligned_malloc = amalloc, *_imp___aligned_free = afree, *_imp___aligned_realloc = arealloc;
static int __cdecl vscp(const char *f, va_list ap) { return vsnprintf(NULL, 0, f, ap); }
void *_imp___vscprintf = vscp;
/* only FFmpeg's own way of writing its log asks for these, and rxback.c puts another in its place */
static void *__cdecl iob(unsigned n) { return NULL; }
void *_imp____acrt_iob_func = iob;
int __cdecl isatty(int fd) { return 0; }

/* FFmpeg's random numbers: for ids in files it would write, nothing secret here */
uint32_t av_get_random_seed(void)
{
    static uint32_t s; LARGE_INTEGER q;
    QueryPerformanceCounter(&q);
    s = (s ^ q.u.LowPart ^ GetTickCount() ^ (GetCurrentThreadId() << 16)) * 1664525u + 1013904223u;
    return s ^ s >> 16;
}
int av_random_bytes(uint8_t *b, size_t n) { while (n) { uint32_t v = av_get_random_seed(); int k; for (k = 0; k < 4 && n; k++, n--) { *b++ = (uint8_t)v; v >>= 8; } } return 0; }
