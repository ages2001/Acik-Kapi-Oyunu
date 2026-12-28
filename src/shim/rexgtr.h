/*
 * rexgtr.h - REXSHIM: a record of the drawing calls (REX_GDITRACE=file)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * For finding out where a wrong pixel comes from.  With REX_GDITRACE set, each
 * drawing call of the program that goes through REXSHIM writes one line: the
 * function, its numbers, and for the DC (and a source DC) what it is - a
 * window with its class and place, or a bitmap with its size and depth -, its
 * origins and its clip box.  Recording is on while the Scroll Lock light is
 * on, or all the time with *file.  32-bit builds; nothing but one comparison per call when it is not used.
 */
#ifndef REXGTR_H
#define REXGTR_H
extern int rexsh_gtr;                                        /* 0: not asked for (shimapi17.c) */
void rexsh_gdi_trace(const char *fn, HDC dc, HDC src, int n, const void *first);
#ifndef _WIN64
#define GTR(fn, dc, src, n, first) if (rexsh_gtr) rexsh_gdi_trace(fn, dc, src, n, &(first))
#else
#define GTR(fn, dc, src, n, first)
#endif
#endif
