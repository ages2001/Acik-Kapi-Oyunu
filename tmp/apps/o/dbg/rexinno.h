/*
 * rexinno.h - RetroExtender: the Windows version an Inno Setup installer asks for
 * by ages2001
 *
 * Such an installer refuses an older Windows with "This program does not
 * support the version of Windows your computer is running."  What it asks for is
 * not in its PE header (VS Code 1.83.1: subsystem version 5.0) but in the
 * compressed header of its data (VS Code 1.83.1: 10.0).
 *
 *   RCDATA 11111  "rDlPtS" CD E6 D7 7B 0B 2A, a version, sizes, the offset of
 *                 the set-up header;
 *   there         "Inno Setup Setup Data (x.y.z) (u)", 64 bytes; a block, found by
 *                 its CRC: packed size, compressed?; its data in pieces of 4096 bytes with
 *                 a CRC before each; LZMA 1 with its 5 bytes of properties;
 *   unpacked      texts, each with its length before it; the numbers of entries
 *                 (languages, messages, ...: 16 or more); MinVersion: Windows,
 *                 Windows NT (major, minor, build), service pack.
 *
 * How many texts and numbers there are differs between the versions of Inno
 * Setup, so the place of MinVersion is looked for by what must stand there;
 * whatever does not fit gives 0, "not known".
 */
#ifndef REXINNO_H
#define REXINNO_H
#include <windows.h>
#include <string.h>
#include <stdio.h>
static volatile DWORD dbg[64]; static volatile int dn;
#define T(x) (dbg[dn & 63] = (DWORD)(x), dn++)

/* (byte by byte: with -oaxt, which this project is built with, Open Watcom took a
 * value of the buffer for unchanged that had been read anew: an installer of Inno
 * Setup 6.7 was not known in one program and known in the other) */
static DWORD rxi_d(const BYTE *p) { return (DWORD)p[0] | (DWORD)p[1] << 8 | (DWORD)p[2] << 16 | (DWORD)p[3] << 24; }
#define RXI_D(p) rxi_d((const BYTE *)(p))
#define RXI_W(p) ((WORD)((p)[0] | (p)[1] << 8))

/* ---- LZMA 1, from the start of a stream, into one buffer (which is the dictionary) ---- */
typedef struct { const BYTE *in; DWORD n, at; DWORD range, code; int bad; } RXI_RC;
#define RXI_PINIT 1024
static int rxi_byte(RXI_RC *r) { if (r->at >= r->n) { r->bad = 1; return 0; } return r->in[r->at++]; }
static int rxi_bit(RXI_RC *r, WORD *p)
{
    DWORD b = (r->range >> 11) * *p; int v;
    if (r->code < b) { r->range = b; *p = (WORD)(*p + ((2048 - *p) >> 5)); v = 0; }
    else { r->range -= b; r->code -= b; *p = (WORD)(*p - (*p >> 5)); v = 1; }
    if (r->range < 0x1000000UL) { r->range <<= 8; r->code = r->code << 8 | (DWORD)rxi_byte(r); }
    return v;
}
static DWORD rxi_tree(RXI_RC *r, WORD *p, int bits) { DWORD m = 1; int i; for (i = 0; i < bits; i++) m = m << 1 | (DWORD)rxi_bit(r, p + m); return m - (1UL << bits); }
static DWORD rxi_rtree(RXI_RC *r, WORD *p, int bits) { DWORD m = 1, s = 0; int i, b; for (i = 0; i < bits; i++) { b = rxi_bit(r, p + m); m = m << 1 | (DWORD)b; s |= (DWORD)b << i; } return s; }
typedef struct { WORD c1, c2, low[16][8], mid[16][8], high[256]; } RXI_LEN;
static DWORD rxi_len(RXI_RC *r, RXI_LEN *l, int ps) { if (!rxi_bit(r, &l->c1)) return rxi_tree(r, l->low[ps], 3); if (!rxi_bit(r, &l->c2)) return 8 + rxi_tree(r, l->mid[ps], 3); return 16 + rxi_tree(r, l->high, 8); }
typedef struct { WORD match[12][16], rep[12], rep0[12], rep0l[12][16], rep1[12], rep2[12], slot[4][64], spec[128], align[16]; RXI_LEN len, rlen; WORD lit[0x300 << 4]; } RXI_P;
/* returns the number of bytes unpacked (less than cap when the input ended or was wrong) */
static DWORD rxi_lzma(const BYTE *in, DWORD n, BYTE *out, DWORD cap)
{
    RXI_RC r; RXI_P *p; int lc, lp, pb, st = 0, i; DWORD o = 0, d0 = 0, d1 = 0, d2 = 0, d3 = 0, L; WORD *q;
    if (n < 10 || in[0] >= 225) return 0;
    lc = in[0] % 9; lp = in[0] / 9 % 5; pb = in[0] / 45; if (lc + lp > 4) return 0;
    if ((p = (RXI_P *)HeapAlloc(GetProcessHeap(), 0, sizeof *p)) == NULL) return 0;
    for (q = (WORD *)p, i = 0; i < (int)(sizeof *p / 2); i++) q[i] = RXI_PINIT;
    r.in = in; r.n = n; r.at = 6; r.range = 0xFFFFFFFFUL; r.code = 0; r.bad = 0;
    for (i = 0; i < 4; i++) r.code = r.code << 8 | (DWORD)rxi_byte(&r);
    while (o < cap && !r.bad) {
        int ps = (int)(o & ((1UL << pb) - 1));
        if (!rxi_bit(&r, &p->match[st][ps])) {                                                  /* a byte as it is */
            DWORD m = 1; WORD *t = p->lit + 0x300 * (((o & ((1UL << lp) - 1)) << lc) + (o ? out[o - 1] >> (8 - lc) : 0));
            if (st >= 7) { DWORD mb = out[o - d0 - 1]; do { int k = (int)(mb >> 7 & 1), b; mb <<= 1; b = rxi_bit(&r, t + ((1 + k) << 8) + m); m = m << 1 | (DWORD)b; if (k != b) break; } while (m < 0x100); }
            while (m < 0x100) m = m << 1 | (DWORD)rxi_bit(&r, t + m);
            out[o++] = (BYTE)m; st = st < 4 ? 0 : st < 10 ? st - 3 : st - 6;
            continue;
        }
        if (rxi_bit(&r, &p->rep[st])) {
            if (!o) break;
            if (!rxi_bit(&r, &p->rep0[st])) {
                if (!rxi_bit(&r, &p->rep0l[st][ps])) { if (d0 >= o) break; st = st < 7 ? 9 : 11; out[o] = out[o - d0 - 1]; o++; continue; }
            } else {
                DWORD d;
                if (!rxi_bit(&r, &p->rep1[st])) d = d1;
                else { if (!rxi_bit(&r, &p->rep2[st])) d = d2; else { d = d3; d3 = d2; } d2 = d1; }
                d1 = d0; d0 = d;
            }
            L = rxi_len(&r, &p->rlen, ps); st = st < 7 ? 8 : 11;
        } else {
            DWORD s;
            d3 = d2; d2 = d1; d1 = d0;
            L = rxi_len(&r, &p->len, ps); st = st < 7 ? 7 : 10;
            s = rxi_tree(&r, p->slot[L < 4 ? L : 3], 6);
            if (s < 4) d0 = s;
            else {
                int k = (int)(s >> 1) - 1; d0 = (2 | (s & 1)) << k;
                if (s < 14) d0 += rxi_rtree(&r, p->spec + d0 - s, k);
                else {
                    DWORD v = 0; int j;
                    for (j = k - 4; j > 0; j--) { int b; r.range >>= 1; b = r.code >= r.range; if (b) r.code -= r.range; if (r.range < 0x1000000UL) { r.range <<= 8; r.code = r.code << 8 | (DWORD)rxi_byte(&r); } v = v << 1 | (DWORD)b; }
                    d0 += v << 4; d0 += rxi_rtree(&r, p->align, 4);
                }
            }
            if (d0 == 0xFFFFFFFFUL) break;                                                      /* the end mark */
        }
        if (d0 >= o) break;
        for (L += 2; L && o < cap; L--, o++) out[o] = out[o - d0 - 1];
    }
    HeapFree(GetProcessHeap(), 0, p);
    return o;
}

static int rxi_ver(DWORD v) { BYTE m = (BYTE)(v >> 24); return v == 0 || (m >= 3 && m <= 12 && (v >> 16 & 0xFF) < 100); }
/* major * 100 + minor in the unpacked header, 0: not found */
static int rexinno_find(const BYTE *b, DWORD n)
{
    DWORD p = 0, L, q; int k, i, c;
    for (k = 0; k < 80 && p + 4 <= n; k++) {
        if (k >= 24)
            for (q = p; q <= p + 32 && q + 200 < n; q += 32) {                                  /* (32 bytes of "lead bytes" in the versions without Unicode) */
                for (i = 0; i < 16 && RXI_D(b + q + i * 4) < 0x20000UL; i++) ;
                if (i < 16 || !RXI_D(b + q) || RXI_D(b + q) > 200) continue;                    /* the first number: languages */
                for (c = 16; c <= 20; c++) {
                    const BYTE *v = b + q + c * 4;                                              /* MinVersion, OnlyBelowVersion: 10 bytes each */
                    if (RXI_D(v + 4) && rxi_ver(RXI_D(v)) && rxi_ver(RXI_D(v + 4)) && RXI_W(v + 8) < 0x1000 && rxi_ver(RXI_D(v + 10)) && rxi_ver(RXI_D(v + 14)))
                        return v[7] * 100 + v[6];
                    if (RXI_D(v) >= 0x20000UL) break;
                }
            }
        L = RXI_D(b + p);
        if (L > n || p + 4 + L > n) break;
        p += 4 + L;
    }
    return 0;
}
static DWORD rxi_crc(const BYTE *b, DWORD n) { DWORD c = 0xFFFFFFFFUL; int k; while (n--) { c ^= *b++; for (k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320UL & (0UL - (c & 1))); } return ~c; }
static int rexinno_at(HANDLE h, DWORD at)
{
    BYTE *in, *raw = NULL, *out = NULL; DWORD n = 0, size = 0, i, m = 0, got, d = 0; int r = 0; const DWORD isz = 0x10000UL, osz = 0x20000UL;
    if ((in = (BYTE *)HeapAlloc(GetProcessHeap(), 0, isz)) == NULL) return 0;
    if (SetFilePointer(h, (LONG)at, NULL, FILE_BEGIN) == at && ReadFile(h, in, isz, &n, NULL) && n > 400 && !memcmp(in, "Inno Setup Setup Data (", 23)) {
        T(0xA7); T(n);
        /* the block: CRC of what follows, its size (4 bytes; 8 since 6.5, behind a part about encryption), compressed? */
        for (i = 64; i < 300 && !d; i++) {
            if (RXI_D(in + i) == rxi_crc(in + i + 4, 5)) { size = RXI_D(in + i + 4); d = i + 9; }
            else if (!RXI_D(in + i + 8) && RXI_D(in + i) == rxi_crc(in + i + 4, 9)) { size = RXI_D(in + i + 4); d = i + 13; }
        }
        T(0xB1); T(d); T(size); T(in[d ? d - 1 : 0]);
        if (d && in[d - 1] == 1 && size > 32 && (raw = (BYTE *)HeapAlloc(GetProcessHeap(), 0, isz)) != NULL && (out = (BYTE *)HeapAlloc(GetProcessHeap(), 0, osz)) != NULL) {
            for (i = d; i + 4 < n && i - d < size; i += 4100) { DWORD l = n - i - 4 < 4096 ? n - i - 4 : 4096; if (i - d + 4 + l > size) l = size - (i - d) - 4; memcpy(raw + m, in + i + 4, l); m += l; }
            got = rxi_lzma(raw, m, out, osz);
            T(0xC0); T(m); T(got); r = rexinno_find(out, got); T(r);
        }
    }
    if (out) HeapFree(GetProcessHeap(), 0, out);
    if (raw) HeapFree(GetProcessHeap(), 0, raw);
    HeapFree(GetProcessHeap(), 0, in);
    return r;
}
/* the version the installer behind h asks for: major * 100 + minor, 0: it is none, or not known */
static int rexinno_wants(HANDLE h)
{
    static const BYTE ID[12] = { 'r','D','l','P','t','S',0xCD,0xE6,0xD7,0x7B,0x0B,0x2A };
    BYTE *b; DWORD n, at, i, pe, end = 0; int k, r = 0; const DWORD CH = 0x10000UL;
    if ((b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, CH)) == NULL) return 0;
    if (SetFilePointer(h, 0, NULL, FILE_BEGIN) == 0 && ReadFile(h, b, 4096, &n, NULL) && n == 4096 && b[0] == 'M' && b[1] == 'Z' && (pe = RXI_D(b + 0x3C)) < 2048 && RXI_D(b + pe) == 0x4550) {
        const BYTE *s = b + pe + 24 + RXI_W(b + pe + 20);
        for (k = RXI_W(b + pe + 6); k > 0 && s + 40 <= b + 4096; k--, s += 40) if (!memcmp(s, ".rsrc", 6)) { at = RXI_D(s + 20); end = at + RXI_D(s + 16); break; }
        for (; end && at < end && !r && at < 0x4000000UL; at += CH - 64) {                       /* its resources only */
            if (SetFilePointer(h, (LONG)at, NULL, FILE_BEGIN) != at || !ReadFile(h, b, CH, &n, NULL) || n < 64) break;
            for (i = 0; i + 60 <= n; i++) if (b[i] == 'r' && !memcmp(b + i, ID, 12)) {
                T(0x1D); T(at + i); T(RXI_D(b + i + 12)); T(RXI_D(b + i + 40)); r = RXI_D(b + i + 12) == 1 ? rexinno_at(h, RXI_D(b + i + 32)) : RXI_D(b + i + 12) == 2 && !RXI_D(b + i + 44) ? rexinno_at(h, RXI_D(b + i + 40)) : 0;
                end = 0; break;
            }
        }
    }
    HeapFree(GetProcessHeap(), 0, b);
    return r;
}
#endif /* REXINNO_H */
