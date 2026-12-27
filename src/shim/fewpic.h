/*
 * fewpic.h - pictures on a display of 16 or 256 colours
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * On such a display REXSHIM gives every pixel the one of the sixteen colours
 * (of 256 the twenty the system keeps) that looks most like it (shimapi17.c).
 * That is right for windows, text and drawings: areas stay even, letters
 * sharp.  A photograph becomes blotches.  So the places where a surface holds
 * a picture are looked for, and only there colours are mixed from those few in
 * a 4 x 4 pattern.
 *
 * A surface is looked at in blocks of 16 x 16 pixels.  How many different
 * colours a block has and how many of its pixels repeat the one on their left
 * tells what it is:
 *
 *    window, text, line drawing    most pixels repeat, few colours; smoothed
 *                                  letters bring more colours, but the paper
 *                                  around them stays
 *    a gradient of rows or columns few colours in a block
 *    a photograph                  many colours, few repeats
 *
 * Blocks that are sure to be a picture and have such neighbours are the seeds;
 * from there the picture spreads to blocks that may be part of one (its even
 * sky, its edge) - across a border whose pixels are a picture's, not over the
 * empty line between it and the text beside it.  An icon of 32 x 32 has no
 * seed and stays as it is.
 */
#ifndef FEWPIC_H
#define FEWPIC_H

#define FP_MAYBE 1
#define FP_SURE  2
#define FP_PIC   4                      /* the answer */
#define FP_EVEN 32                      /* one colour */
#define FP_LEFT  64                     /* its left, right, upper, lower edge is even: no picture goes on across it */
#define FP_RIGHT 128
#define FP_UP    8
#define FP_DOWN  16
typedef struct { DWORD set[8], lc, rc; WORD flat, all, lf, rf, tf, bf, rows, wide; } FPSTAT;      /* a block being looked at; lf .. bf: how many of an edge's pixels repeat */

#ifndef FP_KEEP
#define FP_KEEP(c) 0                    /* a colour that is not to be mixed */
#endif
#define FP_BLOCKS(n) (((n) + 15) >> 4)

/* one row more of a band of blocks: st has FP_BLOCKS(w) entries, all 0 before the band's first row */
static void fp_look(const DWORD *s, int w, FPSTAT *st)
{
    int x, e; DWORD c, last = ~s[0];
    for (x = 0; x < w; st++) {
        int flat = 0, x0 = x;
        e = x + 16 < w ? x + 16 : w; st->all = (WORD)(st->all + (e - x));
        for (; x < e; x++) {
            c = s[x];
            if (!((c ^ last) & 0xFFFFFFUL)) { flat++; continue; }
            last = c;
            c = ((c >> 9) & 0x7C00) | ((c >> 6) & 0x03E0) | ((c >> 3) & 0x001F);
            c = (DWORD)(c * 0x9E3779B1UL) >> 24;                /* one of 256 places */
            st->set[c >> 5] |= 1UL << (c & 31);
        }
        c = s[e - 1] & 0xFFFFFFUL; last = s[e - 1];
        if (st->rows) { if (st->lc == (s[x0] & 0xFFFFFFUL)) st->lf++; if (st->rc == c) st->rf++; } else { st->tf = (WORD)flat; st->wide = (WORD)(e - x0); }
        st->lc = s[x0] & 0xFFFFFFUL; st->rc = c; st->bf = (WORD)flat; st->rows++;
        st->flat = (WORD)(st->flat + flat);
    }
}
static int fp_bits(DWORD v) { v -= (v >> 1) & 0x55555555UL; v = (v & 0x33333333UL) + ((v >> 2) & 0x33333333UL); return (int)((DWORD)(((v + (v >> 4)) & 0x0F0F0F0FUL) * 0x01010101UL) >> 24); }
static BYTE fp_kind(const FPSTAT *st)
{
    int i, n = 0, a = st->all;
    if (!a) return 0;
    for (i = 0; i < 8; i++) n += fp_bits(st->set[i]);
    if (st->flat >= a - 1) return FP_EVEN;
    i = n * 256 >= 36 * a && n >= 12 && st->flat * 8 <= a * 3 ? FP_SURE | FP_MAYBE : n >= 6 && st->flat * 4 <= a * 3 ? FP_MAYBE : 0;
    if (st->lf * 2 > st->rows) i |= FP_LEFT;
    if (st->rf * 2 > st->rows) i |= FP_RIGHT;
    if (st->tf * 2 > st->wide) i |= FP_UP;
    if (st->bf * 2 > st->wide) i |= FP_DOWN;
    return (BYTE)i;
}
/* f: bw x bh blocks as fp_kind sees them; sets FP_PIC.  t: as many bytes to work with */
static void fp_spread(BYTE *f, BYTE *t, int bw, int bh)
{
    int x, y, n, more;
    for (n = 0; n < bw * bh; n++) { f[n] &= ~FP_PIC; t[n] = 0; }
    for (y = 0; y < bh; y++) for (x = 0; x < bw; x++) {
        BYTE *p = f + y * bw + x; int k = 0, dx, dy;
        if (!(*p & FP_SURE)) continue;
        for (dy = -1; dy <= 1; dy++) for (dx = -1; dx <= 1; dx++)
            if ((dx || dy) && x + dx >= 0 && x + dx < bw && y + dy >= 0 && y + dy < bh && (p[dy * bw + dx] & FP_SURE)) k++;
        if (k >= 4) *p |= FP_PIC;
    }
    do {
        more = 0;
        for (y = 0; y < bh; y++) for (x = 0; x < bw; x++) {
            BYTE *p = f + y * bw + x;
            if ((*p & (FP_PIC | FP_MAYBE)) != FP_MAYBE) continue;
            if ((x && (p[-1] & FP_PIC) && !(*p & FP_LEFT)) || (x + 1 < bw && (p[1] & FP_PIC) && !(*p & FP_RIGHT)) ||
                (y && (p[-bw] & FP_PIC) && !(*p & FP_UP)) || (y + 1 < bh && (p[bw] & FP_PIC) && !(*p & FP_DOWN))) { *p |= FP_PIC; more = 1; }
        }
    } while (more);
    /* a picture is a rectangle: its even parts, too, where most of the rectangle is one already */
    for (y = 0; y < bh; y++) for (x = 0; x < bw; x++) {
        int x0 = x, x1 = x, y0 = y, y1 = y, k = 0, i, j;
        if (!(f[y * bw + x] & FP_PIC) || t[y * bw + x]) continue;
        t[y * bw + x] = 1;                                      /* belongs to the one looked at now or to one before it */
        do {
            more = 0;
            for (j = y0 ? y0 - 1 : 0; j <= y1 + 1 && j < bh; j++) for (i = x0 ? x0 - 1 : 0; i <= x1 + 1 && i < bw; i++) {
                BYTE *p = t + j * bw + i;
                if (!(f[j * bw + i] & FP_PIC) || *p) continue;
                if (!((i && p[-1]) || (i + 1 < bw && p[1]) || (j && p[-bw]) || (j + 1 < bh && p[bw]))) continue;
                *p = 1; more = 1;
                if (i < x0) x0 = i;
                if (i > x1) x1 = i;
                if (j < y0) y0 = j;
                if (j > y1) y1 = j;
            }
        } while (more);
        for (j = y0; j <= y1; j++) for (i = x0; i <= x1; i++) if (f[j * bw + i] & FP_PIC) k++;
        if (k * 3 >= (x1 - x0 + 1) * (y1 - y0 + 1) * 2)
            for (j = y0; j <= y1; j++) for (i = x0; i <= x1; i++) if (!(f[j * bw + i] & FP_EVEN)) { f[j * bw + i] |= FP_PIC; t[j * bw + i] = 1; }
    }
}

/* The mixing is the one REXDX uses for its frames (dxscreen.c): the average of
 * the light counts, on a curve between the numbers and a monitor's, straight
 * for the dark half; a colour far from the wanted one costs extra. */
#define FP_MAX 20
#define FP_CELL(r, g, b) (((r) >> 4) << 8 | ((g) >> 4) << 4 | (b) >> 4)
static struct { int ok, n; DWORD own[2 * FP_MAX]; BYTE cell[512]; int q[FP_MAX][3], lum[FP_MAX], at[16], lv[16]; long rgb[FP_MAX][3]; BYTE val[FP_MAX], have[512], pat[4096][16]; } g_mix;      /* ok: -1 = not wanted */
static const BYTE g_fpbay[16] = { 14, 2, 10, 5, 11, 6, 15, 3, 0, 9, 4, 12, 7, 13, 1, 8 };      /* (dxscreen.c says why this order) */
static int fp_curve(int v)
{
    double x, y; int i;
    if (v <= 0) return 0;
    if (v < 160) return fp_curve(160) * v / 160;
    x = v / 255.0; y = x; x = x * x * x; x = x * x * (v / 255.0) * (v / 255.0);       /* y = x ^ (8/5): the fifth root of x ^ 8 */
    for (i = 0; i < 12; i++) y -= (y * y * y * y * y - x) / (5 * y * y * y * y);
    return (int)(4080.0 * y + 0.5);
}
static void fp_init(const DWORD *rgb, const BYTE *val, int n, int nt31)       /* the n colours, 0x00RRGGBB, and what is stored for each */
{
    static const DWORD vga[9] = { 0, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0x808080, 0xC0C0C0 };
    static const DWORD n31[9] = { 0, 0xA80057, 0x00A857, 0xA8A857, 0x0000A8, 0xA857A8, 0x57A8A8, 0x87888F, 0xC0C7C8 };       /* what NT 3.1's VGA driver shows for them */
    int i, k;
    g_mix.n = n; memset(g_mix.cell, 0, sizeof g_mix.cell);
    for (i = 0; i < n; i++) {
        DWORD c = rgb[i] & 0xFFFFFFUL; g_mix.own[2 * i] = c;
        for (k = 0; k < 9 && nt31; k++) if (c == vga[k]) { c = n31[k]; break; }
        g_mix.own[2 * i + 1] = c;                                   /* (by its name and as the driver shows it) */
        for (k = 0; k < 54; k++) {                                  /* the cells it lies in or next to */
            DWORD o = g_mix.own[2 * i + (k >= 27)]; int j = k % 27, r = (int)(o >> 16) + j % 3 - 1, g = (int)((o >> 8) & 255) + j / 3 % 3 - 1, b = (int)(o & 255) + j / 9 - 1, x;
            if (r < 0 || g < 0 || b < 0 || r > 255 || g > 255 || b > 255) continue;
            x = FP_CELL(r, g, b); g_mix.cell[x >> 3] |= (BYTE)(1 << (x & 7));
        }
        g_mix.rgb[i][0] = (long)(c >> 16); g_mix.rgb[i][1] = (long)((c >> 8) & 255); g_mix.rgb[i][2] = (long)(c & 255); g_mix.val[i] = val[i];
        for (k = 0; k < 3; k++) g_mix.q[i][k] = fp_curve((int)g_mix.rgb[i][k]);
        g_mix.lum[i] = g_mix.q[i][0] * 77 + g_mix.q[i][1] * 150 + g_mix.q[i][2] * 29;
    }
    for (i = 0; i < 16; i++) { g_mix.at[i] = !i ? 0 : i == 15 ? 255 : i * 16 + 8; g_mix.lv[i] = fp_curve(g_mix.at[i]); }
    memset(g_mix.have, 0, sizeof g_mix.have); g_mix.ok = 1;
}
/* One of the display's own colours, or one step beside it, is shown as it is: mixed, the
 * window's grey in a picture's blocks had a dot of another colour in every sixteenth place
 * (WPF draws its whole window as one surface). */
static int fp_own(DWORD c)
{
    int i, r = (int)(c >> 16) & 255, g = (int)(c >> 8) & 255, b = (int)c & 255, k = FP_CELL(r, g, b);
    if (!(g_mix.cell[k >> 3] & (1 << (k & 7)))) return 0;
    for (i = 0; i < 2 * g_mix.n; i++) {
        int x = r - (int)(g_mix.own[i] >> 16), y = g - (int)((g_mix.own[i] >> 8) & 255), z = b - (int)(g_mix.own[i] & 255);
        if (x >= -1 && x <= 1 && y >= -1 && y <= 1 && z >= -1 && z <= 1) break;
    }
    return i < 2 * g_mix.n;
}
static const BYTE *fp_mix(DWORD c)                     /* a colour's 16 places: what is stored there */
{
    int k = (int)(((c >> 12) & 0xF00) | ((c >> 8) & 0xF0) | ((c >> 4) & 15)), i, j, n, ch, e[3]; long pen[FP_MAX]; BYTE cd[16]; BYTE *o = g_mix.pat[k];
    if (g_mix.have[k >> 3] & (1 << (k & 7))) return o;
    e[0] = e[1] = e[2] = 0;
    for (i = 0; i < g_mix.n; i++) { long r = g_mix.at[k >> 8] - g_mix.rgb[i][0], g = g_mix.at[(k >> 4) & 15] - g_mix.rgb[i][1], b = g_mix.at[k & 15] - g_mix.rgb[i][2]; pen[i] = (r * r * 3 + g * g * 4 + b * b * 2) * 77; }
    for (n = 0; n < 16; n++) {
        int best = 0, w[3]; long bd = 0x7FFFFFFFL;
        w[0] = g_mix.lv[k >> 8] + e[0]; w[1] = g_mix.lv[(k >> 4) & 15] + e[1]; w[2] = g_mix.lv[k & 15] + e[2];
        for (i = 0; i < g_mix.n; i++) { long r = w[0] - g_mix.q[i][0], g = w[1] - g_mix.q[i][1], b = w[2] - g_mix.q[i][2], d = r * r * 3 + g * g * 4 + b * b * 2 + pen[i]; if (d < bd) { bd = d; best = i; } }
        cd[n] = (BYTE)best;
        for (ch = 0; ch < 3; ch++) e[ch] = w[ch] - g_mix.q[best][ch];
    }
    for (i = 1; i < 16; i++) { BYTE t = cd[i]; for (j = i; j > 0 && g_mix.lum[cd[j - 1]] > g_mix.lum[t]; j--) cd[j] = cd[j - 1]; cd[j] = t; }
    for (i = 0; i < 16; i++) o[i] = g_mix.val[cd[g_fpbay[i]]];
    g_mix.have[k >> 3] |= (BYTE)(1 << (k & 7));
    return o;
}
/* A row of a surface of w pixels: n has what is stored for each pixel in a window;
 * in the blocks of pictures it gets the mixed colours.  ax, ay: where on the screen the
 * row begins (the pattern's place).  f: the flags of this row's band of blocks, bw of
 * them.  A block at a picture's edge holds some of the window beside it: runs of the
 * colour that goes on in the neighbour block stay (up, dn: the rows before and after
 * the band, or NULL), and long ones of the window's colour left and right of the
 * picture (it may end with the surface). */
static void fp_row(const DWORD *s, const DWORD *up, const DWORD *dn, BYTE *n, int w, int ax, int ay, const BYTE *f, int bw)
{
    int b, x, e, i, r, k, l, a, z; DWORD o[6]; BYTE least[6];
    for (b = 0; b < bw; b = z) {
        if (!(f[b] & FP_PIC)) { z = b + 1; continue; }
        for (z = b + 1; z < bw && (f[z] & FP_PIC); z++) ;       /* the blocks b .. z-1 are one picture */
        for (a = b; a < z; a++) {
            x = a << 4; e = x + 16 < w ? x + 16 : w; k = 0;
            if (b) { o[k] = s[(b << 4) - 1] & 0xFFFFFFUL; least[k++] = (BYTE)(a == b ? 3 : 8); }
            if (z < bw) { o[k] = s[z << 4] & 0xFFFFFFUL; least[k++] = (BYTE)(a == z - 1 ? 3 : 8); }
            if (up && !(f[a - bw] & FP_PIC)) { o[k] = up[(x + e) >> 1] & 0xFFFFFFUL; least[k++] = 3; }
            if (dn && !(f[a + bw] & FP_PIC)) { o[k] = dn[(x + e) >> 1] & 0xFFFFFFUL; least[k++] = 3; }
            while (x < e) {
                DWORD c = s[x] & 0xFFFFFFUL;
                for (r = x + 1; r < e && (s[r] & 0xFFFFFFUL) == c; r++) ;
                for (l = i = 0; i < k && !l; i++) l = o[i] == c && r - x >= least[i];
                if (l || FP_KEEP(c) || fp_own(c)) { x = r; continue; }
                { const BYTE *p = fp_mix(c) + (ay & 3) * 4; for (; x < r; x++) n[x] = p[(x + ax) & 3]; }
            }
        }
    }
}
#endif
