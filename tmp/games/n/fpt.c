#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char BYTE; typedef unsigned short WORD; typedef unsigned int DWORD;
#include "fewpic.h"
int main(int c, char **v) { int w = atoi(v[2]), h = atoi(v[3]), bw = FP_BLOCKS(w), bh = FP_BLOCKS(h), x, y, b, n = 0; DWORD *p = malloc(w * h * 4); FPSTAT *st = calloc(bw, sizeof *st); BYTE *f = malloc(bw * bh), *t = malloc(bw * bh);
  FILE *i = fopen(v[1], "rb"); for (x = 0; x < w * h; x++) { int r = fgetc(i), g = fgetc(i), l = fgetc(i); p[x] = r << 16 | g << 8 | l; }
  for (b = 0; b < bh; b++) { memset(st, 0, bw * sizeof *st); for (y = b << 4; y < (b << 4) + 16 && y < h; y++) fp_look(p + y * w, w, st); for (x = 0; x < bw; x++) f[b * bw + x] = fp_kind(st + x); }
  for (b = 0; b < bh; b++) { for (x = 0; x < bw; x++) putchar(f[b * bw + x] & FP_EVEN ? '.' : f[b * bw + x] & FP_SURE ? 'S' : f[b * bw + x] & FP_MAYBE ? 'm' : '-'); putchar('\n'); }
  fp_spread(f, t, bw, bh); for (b = 0; b < bw * bh; b++) n += (f[b] & FP_PIC) != 0; printf("%d of %d blocks are a picture\n", n, bw * bh); return 0; }
