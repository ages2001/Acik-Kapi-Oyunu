/*
 * shimapi86.c - RetroExtender shim, batch 86: PNG images
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Icons whose images are PNG files (Windows Vista and later): the 256x256
 * image of most icons, and every image of some - Notepad++ 8.9's toolbar
 * icons are 16x16 PNG only ("IconList::addIcon : LoadIcon() function return
 * null", measured on NT 3.51).  The systems before Vista read none of them.
 *
 * rexsh_png_dib turns a PNG file into the DIB of an icon image (a
 * BITMAPINFOHEADER of twice the height, 32-bit colour bottom-up, then the
 * AND mask from the alpha channel), the form shimapi41.c builds icons from.
 *
 * The decoder: zlib inflate (stored, fixed and dynamic Huffman blocks), the
 * five PNG filters, colour types 0 (grey), 2 (RGB), 3 (palette, tRNS), 4
 * (grey + alpha) and 6 (RGBA), bit depths 1-16 (16 is reduced to 8),
 * interlaced (Adam7) or not.
 */
#define REXAPI
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

/* ---- inflate ---- */
typedef struct {
    const BYTE *in; DWORD inlen, pos; DWORD bitbuf; int bitcnt;
    BYTE *out; DWORD outlen, outcap; int err;
} INF86;
typedef struct { WORD count[16]; WORD sym[320]; } HUF86;

static int bits86(INF86 *s, int n)
{
    DWORD v;
    while (s->bitcnt < n) {
        if (s->pos >= s->inlen) { s->err = 1; return 0; }
        s->bitbuf |= (DWORD)s->in[s->pos++] << s->bitcnt;
        s->bitcnt += 8;
    }
    v = s->bitbuf & ((1UL << n) - 1);
    s->bitbuf >>= n; s->bitcnt -= n;
    return (int)v;
}
static int build86(HUF86 *h, const BYTE *len, int n)
{
    WORD offs[16]; int i, left = 1;
    for (i = 0; i < 16; i++) h->count[i] = 0;
    for (i = 0; i < n; i++) h->count[len[i]]++;
    if (h->count[0] == n) return 0;
    for (i = 1; i < 16; i++) { left <<= 1; left -= h->count[i]; if (left < 0) return -1; }
    offs[1] = 0;
    for (i = 1; i < 15; i++) offs[i + 1] = (WORD)(offs[i] + h->count[i]);
    for (i = 0; i < n; i++) if (len[i]) h->sym[offs[len[i]]++] = (WORD)i;
    return left;
}
static int decode86(INF86 *s, const HUF86 *h)
{
    int code = 0, first = 0, index = 0, len, count;
    for (len = 1; len < 16; len++) {
        code |= bits86(s, 1);
        if (s->err) return -1;
        count = h->count[len];
        if (code - count < first) return h->sym[index + (code - first)];
        index += count; first += count;
        first <<= 1; code <<= 1;
    }
    s->err = 1;
    return -1;
}
static int put86(INF86 *s, BYTE b)
{
    if (s->outlen >= s->outcap) {
        DWORD nc = s->outcap ? s->outcap * 2 : 65536; BYTE *nb;
        if (nc > 64UL * 1024 * 1024) { s->err = 1; return 0; }
        nb = s->out ? (BYTE *)HeapReAlloc(GetProcessHeap(), 0, s->out, nc) : (BYTE *)HeapAlloc(GetProcessHeap(), 0, nc);
        if (!nb) { s->err = 1; return 0; }
        s->out = nb; s->outcap = nc;
    }
    s->out[s->outlen++] = b;
    return 1;
}
static const WORD lbase86[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
static const BYTE lext86[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
static const WORD dbase86[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
static const BYTE dext86[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };

static int codes86(INF86 *s, const HUF86 *lc, const HUF86 *dc)
{
    int sym, len, d;
    for (;;) {
        sym = decode86(s, lc);
        if (s->err || sym < 0) return -1;
        if (sym < 256) { if (!put86(s, (BYTE)sym)) return -1; continue; }
        if (sym == 256) return 0;
        sym -= 257;
        if (sym >= 29) return -1;
        len = lbase86[sym] + bits86(s, lext86[sym]);
        sym = decode86(s, dc);
        if (s->err || sym < 0 || sym >= 30) return -1;
        d = dbase86[sym] + bits86(s, dext86[sym]);
        if (s->err || (DWORD)d > s->outlen) return -1;
        while (len--) if (!put86(s, s->out[s->outlen - d])) return -1;
    }
}
static int inflate86(INF86 *s)
{
    static const BYTE ord[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
    int last, type, i;
    HUF86 *lc = (HUF86 *)HeapAlloc(GetProcessHeap(), 0, sizeof(HUF86) * 2), *dc;
    BYTE lens[320];
    if (!lc) return -1;
    dc = lc + 1;
    do {
        last = bits86(s, 1); type = bits86(s, 2);
        if (s->err) break;
        if (type == 0) {                                  /* stored */
            DWORD n;
            s->bitbuf = 0; s->bitcnt = 0;
            if (s->pos + 4 > s->inlen) { s->err = 1; break; }
            n = s->in[s->pos] | (s->in[s->pos + 1] << 8);
            s->pos += 4;
            if (s->pos + n > s->inlen) { s->err = 1; break; }
            while (n--) if (!put86(s, s->in[s->pos++])) break;
        } else if (type == 1) {                           /* fixed Huffman */
            for (i = 0; i < 144; i++) lens[i] = 8;
            for (; i < 256; i++) lens[i] = 9;
            for (; i < 280; i++) lens[i] = 7;
            for (; i < 288; i++) lens[i] = 8;
            build86(lc, lens, 288);
            for (i = 0; i < 30; i++) lens[i] = 5;
            build86(dc, lens, 30);
            if (codes86(s, lc, dc)) s->err = 1;
        } else if (type == 2) {                           /* dynamic Huffman */
            int nlen = bits86(s, 5) + 257, ndist = bits86(s, 5) + 1, ncode = bits86(s, 4) + 4, idx = 0;
            if (s->err || nlen > 286 || ndist > 30) { s->err = 1; break; }
            for (i = 0; i < 19; i++) lens[ord[i]] = (BYTE)(i < ncode ? bits86(s, 3) : 0);
            if (build86(lc, lens, 19) != 0) { s->err = 1; break; }
            while (idx < nlen + ndist && !s->err) {
                int sym = decode86(s, lc), rep, v = 0;
                if (sym < 0) { s->err = 1; break; }
                if (sym < 16) { lens[idx++] = (BYTE)sym; continue; }
                if (sym == 16) { if (!idx) { s->err = 1; break; } v = lens[idx - 1]; rep = 3 + bits86(s, 2); }
                else if (sym == 17) rep = 3 + bits86(s, 3);
                else rep = 11 + bits86(s, 7);
                if (idx + rep > nlen + ndist) { s->err = 1; break; }
                while (rep--) lens[idx++] = (BYTE)v;
            }
            if (s->err) break;
            if (build86(lc, lens, nlen) < 0 || build86(dc, lens + nlen, ndist) < 0) { s->err = 1; break; }
            if (codes86(s, lc, dc)) s->err = 1;
        } else s->err = 1;
    } while (!last && !s->err);
    HeapFree(GetProcessHeap(), 0, lc);
    return s->err ? -1 : 0;
}

/* ---- PNG ---- */
static DWORD be86(const BYTE *p) { return ((DWORD)p[0] << 24) | ((DWORD)p[1] << 16) | ((DWORD)p[2] << 8) | p[3]; }
static int paeth86(int a, int b, int c)
{
    int p = a + b - c, pa = p > a ? p - a : a - p, pb = p > b ? p - b : b - p, pc = p > c ? p - c : c - p;
    if (pa <= pb && pa <= pc) return a;
    return pb <= pc ? b : c;
}
/* undo the filters of one (sub)image in place; rows of rb bytes, bpp bytes per pixel */
static int unfilter86(BYTE *d, int w, int h, int rb, int bpp, BYTE *outrows)
{
    int y, x; BYTE *prev = NULL;
    for (y = 0; y < h; y++) {
        int ft = d[y * (rb + 1)]; BYTE *src = d + y * (rb + 1) + 1, *dst = outrows + y * rb;
        for (x = 0; x < rb; x++) {
            int a = x >= bpp ? dst[x - bpp] : 0, b = prev ? prev[x] : 0, c = (prev && x >= bpp) ? prev[x - bpp] : 0, v = src[x];
            switch (ft) {
            case 0: break;
            case 1: v += a; break;
            case 2: v += b; break;
            case 3: v += (a + b) / 2; break;
            case 4: v += paeth86(a, b, c); break;
            default: return -1;
            }
            dst[x] = (BYTE)v;
        }
        prev = dst;
    }
    (void)w;
    return 0;
}
/* one sample of a row of packed samples */
static int samp86(const BYTE *row, int i, int depth)
{
    if (depth == 8) return row[i];
    if (depth == 16) return row[i * 2];
    { int per = 8 / depth, sh = (per - 1 - (i % per)) * depth; return (row[i / per] >> sh) & ((1 << depth) - 1); }
}
static void pixel86(const BYTE *row, int x, int ct, int depth, const BYTE *pal, int npal, const BYTE *trns, int ntrns, BYTE *bgra)
{
    int r = 0, g = 0, b = 0, a = 255, scale = depth < 8 ? 255 / ((1 << depth) - 1) : 1;
    switch (ct) {
    case 0: r = g = b = samp86(row, x, depth) * (depth < 8 ? scale : 1);
        if (ntrns >= 2 && depth <= 8 && samp86(row, x, depth) == ((trns[0] << 8) | trns[1])) a = 0;
        break;
    case 2: r = samp86(row, x * 3, depth); g = samp86(row, x * 3 + 1, depth); b = samp86(row, x * 3 + 2, depth); break;
    case 3: { int i = samp86(row, x, depth);
        if (i < npal) { r = pal[i * 3]; g = pal[i * 3 + 1]; b = pal[i * 3 + 2]; }
        if (i < ntrns) a = trns[i];
        break; }
    case 4: r = g = b = samp86(row, x * 2, depth); a = samp86(row, x * 2 + 1, depth); break;
    case 6: r = samp86(row, x * 4, depth); g = samp86(row, x * 4 + 1, depth); b = samp86(row, x * 4 + 2, depth); a = samp86(row, x * 4 + 3, depth); break;
    }
    bgra[0] = (BYTE)b; bgra[1] = (BYTE)g; bgra[2] = (BYTE)r; bgra[3] = (BYTE)a;
}

/* PNG -> 32-bit top-down BGRA (HeapAlloc); NULL when it is no PNG this reads */
BYTE *rexsh_png_bgra(const BYTE *p, DWORD n, int *pw, int *ph)
{
    DWORD pos = 8, idatlen = 0; BYTE *idat = NULL, *pix = NULL, pal[768]; BYTE trns[256];
    int w = 0, h = 0, depth = 0, ct = 0, il = 0, npal = 0, ntrns = 0, ch, bpp;
    INF86 s;
    if (n < 33 || memcmp(p, "\x89PNG\r\n\x1a\n", 8)) return NULL;
    while (pos + 12 <= n) {
        DWORD len = be86(p + pos); const BYTE *t = p + pos + 4, *d = p + pos + 8;
        if (len > n - pos - 12) break;
        if (!memcmp(t, "IHDR", 4) && len >= 13) {
            w = (int)be86(d); h = (int)be86(d + 4); depth = d[8]; ct = d[9]; il = d[12];
        } else if (!memcmp(t, "PLTE", 4)) {
            npal = (int)(len / 3); if (npal > 256) npal = 256; memcpy(pal, d, (size_t)npal * 3);
        } else if (!memcmp(t, "tRNS", 4)) {
            ntrns = len > 256 ? 256 : (int)len; memcpy(trns, d, (size_t)ntrns);
        } else if (!memcmp(t, "IDAT", 4)) {
            BYTE *ni = idat ? (BYTE *)HeapReAlloc(GetProcessHeap(), 0, idat, idatlen + len + 1) : (BYTE *)HeapAlloc(GetProcessHeap(), 0, len + 1);
            if (!ni) break;
            idat = ni; memcpy(idat + idatlen, d, len); idatlen += len;
        } else if (!memcmp(t, "IEND", 4)) break;
        pos += 12 + len;
    }
    if (!idat || w <= 0 || h <= 0 || w > 4096 || h > 4096 || idatlen < 2) { if (idat) HeapFree(GetProcessHeap(), 0, idat); return NULL; }
    ch = ct == 0 ? 1 : ct == 2 ? 3 : ct == 3 ? 1 : ct == 4 ? 2 : ct == 6 ? 4 : 0;
    if (!ch || (depth != 1 && depth != 2 && depth != 4 && depth != 8 && depth != 16)) { HeapFree(GetProcessHeap(), 0, idat); return NULL; }
    memset(&s, 0, sizeof s);
    s.in = idat + 2; s.inlen = idatlen - 2;               /* the zlib header */
    if (inflate86(&s) || !s.out) { if (s.out) HeapFree(GetProcessHeap(), 0, s.out); HeapFree(GetProcessHeap(), 0, idat); return NULL; }
    HeapFree(GetProcessHeap(), 0, idat);
    bpp = (ch * depth + 7) / 8;
    pix = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (DWORD)w * h * 4);
    if (pix) {
        static const int sx0[7] = { 0,4,0,2,0,1,0 }, sy0[7] = { 0,0,4,0,2,0,1 }, dx[7] = { 8,8,4,4,2,2,1 }, dy[7] = { 8,8,8,4,4,2,2 };
        int pass, npass = il ? 7 : 1; DWORD off = 0; int ok = 1;
        for (pass = 0; pass < npass && ok; pass++) {
            int pw2 = il ? (w - sx0[pass] + dx[pass] - 1) / dx[pass] : w;
            int ph2 = il ? (h - sy0[pass] + dy[pass] - 1) / dy[pass] : h;
            int rb, y, x; BYTE *rows;
            if (pw2 <= 0 || ph2 <= 0) continue;
            rb = (pw2 * ch * depth + 7) / 8;
            if (off + (DWORD)(rb + 1) * ph2 > s.outlen) { ok = 0; break; }
            rows = (BYTE *)HeapAlloc(GetProcessHeap(), 0, (DWORD)rb * ph2);
            if (!rows || unfilter86(s.out + off, pw2, ph2, rb, bpp, rows)) { if (rows) HeapFree(GetProcessHeap(), 0, rows); ok = 0; break; }
            for (y = 0; y < ph2; y++)
                for (x = 0; x < pw2; x++) {
                    int X = il ? sx0[pass] + x * dx[pass] : x, Y = il ? sy0[pass] + y * dy[pass] : y;
                    pixel86(rows + y * rb, x, ct, depth, pal, npal, trns, ntrns, pix + ((DWORD)Y * w + X) * 4);
                }
            HeapFree(GetProcessHeap(), 0, rows);
            off += (DWORD)(rb + 1) * ph2;
        }
        if (!ok) { HeapFree(GetProcessHeap(), 0, pix); pix = NULL; }
    }
    HeapFree(GetProcessHeap(), 0, s.out);
    if (pix) { *pw = w; *ph = h; }
    return pix;
}

/* PNG -> the DIB of an icon image (HeapAlloc), its size in *outsz */
BYTE *rexsh_png_dib(const BYTE *p, DWORD n, DWORD *outsz)
{
    int w, h, x, y, xs, as; BYTE *px = rexsh_png_bgra(p, n, &w, &h), *d, *xr, *ar; BITMAPINFOHEADER *bh; DWORD sz;
    if (!px) return NULL;
    xs = w * 4; as = ((w + 31) / 32) * 4;
    sz = sizeof(BITMAPINFOHEADER) + (DWORD)xs * h + (DWORD)as * h;
    d = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sz);
    if (!d) { HeapFree(GetProcessHeap(), 0, px); return NULL; }
    bh = (BITMAPINFOHEADER *)d;
    bh->biSize = sizeof *bh; bh->biWidth = w; bh->biHeight = h * 2; bh->biPlanes = 1; bh->biBitCount = 32;
    xr = d + sizeof *bh; ar = xr + xs * h;
    for (y = 0; y < h; y++) {
        const BYTE *s = px + (DWORD)(h - 1 - y) * w * 4;       /* bottom-up */
        memcpy(xr + y * xs, s, (size_t)xs);
        for (x = 0; x < w; x++) if (s[x * 4 + 3] < 128) ar[y * as + x / 8] |= (BYTE)(0x80 >> (x & 7));
    }
    HeapFree(GetProcessHeap(), 0, px);
    *outsz = sz;
    return d;
}
/* for REXWRT.DLL, which shows the pictures of programs: the pixels (blue, green, red, alpha; top line first), to be freed with HeapFree */
REXAPI BYTE *WINAPI rex_PngBGRA(const BYTE *p, DWORD n, int *w, int *h) { return p && w && h ? rexsh_png_bgra(p, n, w, h) : NULL; }
