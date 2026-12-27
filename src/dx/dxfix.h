/*
 * dxfix.h - RetroExtender DirectX: 64-bit products and quotients of whole numbers
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * What the rasteriser needs of the 386's wide multiplication and division.
 * C has no words for "the upper half of a product", and Open Watcom calls its
 * library for every 64-bit shift.
 */
#ifndef DXFIX_H
#define DXFIX_H

#ifdef __WATCOMC__
int mulh(int a, int b);                         /* a * b >> 32 */
#pragma aux mulh = "imul edx" parm [eax] [edx] value [edx] modify exact [eax edx];
int muls(int a, int b, int s);                  /* the lower 32 bits of a * b >> s, s 0 to 31 */
#pragma aux muls = "imul edx" "shrd eax,edx,cl" parm [eax] [edx] [ecx] value [eax] modify exact [eax edx];
int mdiv(int a, int b, int c);                  /* a * b / c; must fit */
#pragma aux mdiv = "imul edx" "idiv ecx" parm [eax] [edx] [ecx] value [eax] modify exact [eax edx];
int crss(int a, int b, int c, int d, int s);    /* a * b - c * d >> s, s 0 to 31 */
#pragma aux crss = "imul edx" "xchg eax,ebx" "mov edi,edx" "imul esi" "sub ebx,eax" "sbb edi,edx" "shrd ebx,edi,cl" parm [eax] [edx] [ebx] [esi] [ecx] value [ebx] modify exact [eax ebx edx edi];
__int64 cros(int a, int b, int c, int d);       /* a * b - c * d */
#pragma aux cros = "imul edx" "xchg eax,ecx" "xchg edx,ebx" "imul edx" "sub ecx,eax" "sbb ebx,edx" "mov eax,ecx" "mov edx,ebx" parm [eax] [edx] [ecx] [ebx] value [edx eax] modify exact [eax ebx ecx edx];
__int64 mulq(__int64 v, DWORD x);               /* v * x, modulo 2^64 */
#pragma aux mulq = "imul edx,ecx" "mov ebx,edx" "mul ecx" "add edx,ebx" parm [edx eax] [ecx] value [edx eax] modify exact [eax ebx edx];
__int64 shiq(int a, int b, int s);              /* a * b >> s with all its bits, s 0 to 31 */
#pragma aux shiq = "imul edx" "shrd eax,edx,cl" "sar edx,cl" parm [eax] [edx] [ecx] value [edx eax] modify exact [eax edx];
__int64 shlq(int a, int b, int s);              /* a * b << s, modulo 2^64 */
#pragma aux shlq = "imul edx" "shld edx,eax,cl" "shl eax,cl" parm [eax] [edx] [ecx] value [edx eax] modify exact [eax edx];
int hi32(__int64 v);
#pragma aux hi32 = "" parm [edx eax] value [edx] modify exact [];
__int64 up32(int v);                            /* v * 2^32 */
#pragma aux up32 = "xor eax,eax" parm [edx] value [edx eax] modify exact [eax];
DWORD norm(__int64 v, int s);                   /* the upper half of v << s */
#pragma aux norm = "shld edx,eax,cl" parm [edx eax] [ecx] value [edx] modify exact [edx];
DWORD rcp62(DWORD q);                           /* 2^62 / q, q from 2^31 on */
#pragma aux rcp62 = "mov edx,3FFFFFFFh" "mov eax,0FFFFFFFFh" "div ecx" parm [ecx] value [eax] modify exact [eax edx];
int bsr(DWORD v);                               /* the highest bit; v is not 0 */
#pragma aux bsr = "bsr eax,eax" parm [eax] value [eax] modify exact [eax];
__int64 f2q(double v);                          /* nearest whole number */
#pragma aux f2q = "sub esp,8" "fistp qword ptr [esp]" "pop eax" "pop edx" parm [8087] value [edx eax] modify exact [eax edx];
double q2d(__int64 v);
#pragma aux q2d = "push edx" "push eax" "fild qword ptr [esp]" "add esp,8" parm [edx eax] value [8087] modify exact [];
#else
static __inline int mulh(int a, int b) { return (int)(((__int64)a * b) >> 32); }
static __inline int muls(int a, int b, int s) { return (int)(((__int64)a * b) >> s); }
static __inline int mdiv(int a, int b, int c) { return (int)(((__int64)a * b) / c); }
static __inline int crss(int a, int b, int c, int d, int s) { return (int)(((__int64)a * b - (__int64)c * d) >> s); }
static __inline __int64 cros(int a, int b, int c, int d) { return (__int64)a * b - (__int64)c * d; }
static __inline __int64 mulq(__int64 v, DWORD x) { return (__int64)((unsigned __int64)v * x); }
static __inline __int64 shiq(int a, int b, int s) { return ((__int64)a * b) >> s; }
static __inline __int64 shlq(int a, int b, int s) { return (__int64)((unsigned __int64)((__int64)a * b) << s); }
static __inline int hi32(__int64 v) { return (int)(v >> 32); }
static __inline __int64 up32(int v) { return (__int64)((unsigned __int64)(DWORD)v << 32); }
static __inline DWORD norm(__int64 v, int s) { return (DWORD)(((unsigned __int64)v << s) >> 32); }
static __inline DWORD rcp62(DWORD q) { return (DWORD)(((((unsigned __int64)1) << 62) - 1) / q); }
static __inline int bsr(DWORD v) { int n = 0; while (v >>= 1) n++; return n; }
static __inline __int64 f2q(double v) { return (__int64)(v < 0 ? v - 0.5 : v + 0.5); }
static __inline double q2d(__int64 v) { return (double)v; }
#endif
#define ABSI(v) ((v) < 0 ? -(v) : (v))
#endif
