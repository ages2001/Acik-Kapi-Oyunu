/*
 * rexdw_ftpre.h - RetroExtender DirectWrite (REXDW): included before every FreeType source file
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * FreeType's smooth rasteriser leaves its inner loop with longjmp() when its
 * work area is full.  REXDW has no C runtime DLL to import setjmp/longjmp
 * from (see rexdwcrt.c), so the compiler's own pair is used instead.
 */
#ifndef REXDW_FTPRE_H
#define REXDW_FTPRE_H
#include <setjmp.h>
#undef setjmp
#undef longjmp
#define setjmp(b)     __builtin_setjmp((void **)(b))
#define longjmp(b, v) __builtin_longjmp((void **)(b), 1)
#endif
