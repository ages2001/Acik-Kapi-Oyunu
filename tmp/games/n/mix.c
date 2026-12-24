/* mix.c: ways to mix a colour from 16 on real pictures.  mix PIC.rgb W H NAME ... : for each way the error of the mean and the noise */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
typedef unsigned char B;
static const B bay[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
static int pal[16][3], Q[16][3], lum[16], at[16], lv[16]; static double L[16][3], P22[16][3];
static const unsigned n31[16] = { 0, 0xA80057, 0x00A857, 0xA8A857, 0x0000A8, 0xA857A8, 0x57A8A8, 0x87888F, 0xC0C7C8, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF };
static const unsigned vga[16] = { 0, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0x808080, 0xC0C0C0, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF };
static int curve(int v) { return v <= 0 ? 0 : v < 160 ? curve(160) * v / 160 : (int)(4080.0 * pow(v / 255.0, 1.6) + .5); }
static void lab(double r, double g, double b, double *o)      /* light 0..1 -> Lab */
{
    double x = (.4124 * r + .3576 * g + .1805 * b) / .9505, y = .2126 * r + .7152 * g + .0722 * b, z = (.0193 * r + .1192 * g + .9505 * b) / 1.089;
#define F(t) ((t) > .008856 ? cbrt(t) : 7.787 * (t) + 16. / 116)
    double fx = F(x), fy = F(y), fz = F(z); o[0] = 116 * fy - 16; o[1] = 500 * (fx - fy); o[2] = 200 * (fy - fz);
}
static void init(const unsigned *p)
{
    int i, k; for (i = 0; i < 16; i++) { for (k = 0; k < 3; k++) { pal[i][k] = (p[i] >> (16 - 8 * k)) & 255; Q[i][k] = curve(pal[i][k]); P22[i][k] = pow(pal[i][k] / 255., 2.2); }
        lum[i] = Q[i][0] * 77 + Q[i][1] * 150 + Q[i][2] * 29; lab(P22[i][0], P22[i][1], P22[i][2], L[i]); }
    for (i = 0; i < 16; i++) { at[i] = !i ? 0 : i == 15 ? 255 : i * 16 + 8; lv[i] = curve(at[i]); }
}
static void place(B *cd, B *o) { int i, k; for (i = 1; i < 16; i++) { B t = cd[i]; for (k = i; k > 0 && lum[cd[k - 1]] > lum[t]; k--) cd[k] = cd[k - 1]; cd[k] = t; } for (i = 0; i < 16; i++) o[i] = cd[bay[i]]; }
static void old(int c, B *o, int pw)
{
    int ix[3] = { c >> 8, (c >> 4) & 15, c & 15 }, i, n, k, e[3] = { 0 }; long pen[16]; B cd[16]; static const int w[3] = { 3, 4, 2 };
    for (i = 0; i < 16; i++) for (pen[i] = k = 0; k < 3; k++) { long d = at[ix[k]] - pal[i][k]; pen[i] += d * d * w[k] * pw; }
    for (n = 0; n < 16; n++) { int best = 0; long bd = 0x7FFFFFFF; for (i = 0; i < 16; i++) { long dd = pen[i]; for (k = 0; k < 3; k++) { long d = lv[ix[k]] + e[k] - Q[i][k]; dd += d * d * w[k]; } if (dd < bd) { bd = dd; best = i; } }
        cd[n] = (B)best; for (k = 0; k < 3; k++) e[k] += lv[ix[k]] - Q[best][k]; }
    place(cd, o);
}
/* exchange: from the nearest start, one place after the other is given to another colour while that lowers
 * J = 16 * |mean - wanted|^2 * A + sum |colour - wanted|^2 (the mean on the curve, the spread on the curve too) */
static long evals;
static void swp(int c, B *o, int A, const int *w)
{
    int ix[3] = { c >> 8, (c >> 4) & 15, c & 15 }, i, j, k, n[16] = { 0 }; long s[3] = { 0 }; double pen[16], J, bj; B cd[16];
    for (i = 0; i < 16; i++) for (pen[i] = k = 0; k < 3; k++) { double d = lv[ix[k]] - Q[i][k]; pen[i] += d * d * w[k]; }
    for (i = j = 0; j < 16; j++) if (pen[j] < pen[i]) i = j;
    n[i] = 16; for (k = 0; k < 3; k++) s[k] = 16 * (Q[i][k] - lv[ix[k]]); J = A * (1. / 16) * (1. * s[0] * s[0] * w[0] + 1. * s[1] * s[1] * w[1] + 1. * s[2] * s[2] * w[2]) + 16 * pen[i];
    for (;;) {
        int bi = -1, bk = 0, bm = 0, m; bj = J - 1;
        for (i = 0; i < 16; i++) if (n[i]) for (j = 0; j < 16; j++) if (j != i) for (m = 1; m <= n[i]; m = m == n[i] ? m + 1 : m * 2 > n[i] ? n[i] : m * 2) {
            double q = 0, x; evals++; for (k = 0; k < 3; k++) { double t = s[k] + (double)m * (Q[j][k] - Q[i][k]); q += t * t * w[k]; }
            x = A * q / 16; { int z; double pp = 0; for (z = 0; z < 16; z++) pp += n[z] * pen[z]; x += pp + m * (pen[j] - pen[i]); }
            if (x < bj) { bj = x; bi = i; bk = j; bm = m; } }
        if (bi < 0) break;
        n[bi] -= bm; n[bk] += bm; for (k = 0; k < 3; k++) s[k] += bm * (long)(Q[bk][k] - Q[bi][k]); J = bj;
    }
    for (i = k = 0; i < 16; i++) for (j = 0; j < n[i]; j++) cd[k++] = (B)i;
    place(cd, o);
}
static B tab[4096][16];
static void rate(const char *nm, const B *p, int w, int h, const char *out)
{
    int x, y, k, i, bw = w / 4, bh = h / 4; double e = 0, e2 = 0, n = 0, hs = 0, tb[3] = { 0 }; long cnt = 0; B *o = malloc(w * h * 3);
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) { const B *s = p + (y * w + x) * 3; int c = (s[0] >> 4) << 8 | (s[1] >> 4) << 4 | s[2] >> 4, v = tab[c][(y & 3) * 4 + (x & 3)]; for (k = 0; k < 3; k++) o[(y * w + x) * 3 + k] = (B)pal[v][k]; }
    for (y = 0; y < bh; y++) for (x = 0; x < bw; x++) {        /* blocks of 4 x 4: what the eye gets */
        double t[3] = { 0 }, m[3] = { 0 }, tn[3] = { 0 }, mn[3] = { 0 }, a[3], b[3], sp = 0, half[4][3] = { { 0 } }; int xx, yy;
        for (yy = 0; yy < 4; yy++) for (xx = 0; xx < 4; xx++) { const B *s = p + ((y * 4 + yy) * w + x * 4 + xx) * 3, *q = o + ((y * 4 + yy) * w + x * 4 + xx) * 3;
            for (k = 0; k < 3; k++) { t[k] += pow(s[k] / 255., 2.2) / 16; m[k] += pow(q[k] / 255., 2.2) / 16; tn[k] += s[k] / 16.; mn[k] += q[k] / 16.; half[(yy & 1) * 2 + (xx & 1)][k] += pow(q[k] / 255., 2.2) / 4; } }
        lab(t[0], t[1], t[2], a); lab(m[0], m[1], m[2], b); e += sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
        { double c1[3], c2[3]; for (k = 0; k < 3; k++) { c1[k] = pow(tn[k] / 255, 2.2); c2[k] = pow(mn[k] / 255, 2.2); } lab(c1[0], c1[1], c1[2], c1 == 0 ? a : a); lab(c2[0], c2[1], c2[2], b); lab(c1[0], c1[1], c1[2], a);
          e2 += sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2])); }
        lab(m[0], m[1], m[2], b); for (i = 0; i < 4; i++) { double z[3]; lab(half[i][0], half[i][1], half[i][2], z); hs += sqrt((z[0] - b[0]) * (z[0] - b[0]) + (z[1] - b[1]) * (z[1] - b[1]) + (z[2] - b[2]) * (z[2] - b[2])) / 4; }
        for (yy = 0; yy < 4; yy++) for (xx = 0; xx < 4; xx++) { const B *q = o + ((y * 4 + yy) * w + x * 4 + xx) * 3; double z[3]; lab(pow(q[0] / 255., 2.2), pow(q[1] / 255., 2.2), pow(q[2] / 255., 2.2), z); sp += ((z[0] - b[0]) * (z[0] - b[0]) + (z[1] - b[1]) * (z[1] - b[1]) + (z[2] - b[2]) * (z[2] - b[2])) / 16; }
        n += sqrt(sp); cnt++; }
    printf("%-14s mean of light off %5.1f  mean of numbers off %5.1f  noise %5.1f  half-size off %5.1f\n", nm, e / cnt, e2 / cnt, n / cnt, hs / cnt);
    if (out) { FILE *f = fopen(out, "wb"); fprintf(f, "P6\n%d %d\n255\n", w, h); fwrite(o, 1, w * h * 3, f); fclose(f); } free(o);
}
int main(int c, char **v)
{
    int w = atoi(v[2]), h = atoi(v[3]), i, k; B *p = malloc(w * h * 3); FILE *f = fopen(v[1], "rb"); char b[200]; clock_t t; static const int w1[3] = { 3, 4, 2 }, w2[3] = { 3, 6, 1 };
    if (!f || fread(p, 1, w * h * 3, f) != (size_t)(w * h * 3)) return 1; fclose(f);
    init(vga); for (i = 0; i < 4096; i++) old(i, tab[i], 77); init(n31); rate("wrong palette", p, w, h, NULL);
    t = clock(); for (i = 0; i < 4096; i++) old(i, tab[i], 77); printf("(%.0f ms) ", (clock() - t) * 1000. / CLOCKS_PER_SEC); sprintf(b, "%s.old.ppm", v[1]); rate("now", p, w, h, b);
    { static const int As[6] = { 2, 4, 8, 16, 32, 100 }; for (k = 0; k < 6; k++) { char nm[30]; t = clock(); evals = 0; for (i = 0; i < 4096; i++) swp(i, tab[i], As[k], w1); printf("(%.0f ms, %ld) ", (clock() - t) * 1000. / CLOCKS_PER_SEC, evals); sprintf(nm, "swap A=%d", As[k]); sprintf(b, "%s.s%d.ppm", v[1], As[k]); rate(nm, p, w, h, b); } }
    return 0;
}
