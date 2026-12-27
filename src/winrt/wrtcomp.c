/*
 * wrtcomp.c - RetroExtender's Windows Runtime: Windows.Storage.Compression
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A Compressor keeps what is written to it and gives it to the stream behind
 * it in one piece when FinishAsync is called; a Decompressor reads that
 * stream to its end at the first ReadAsync.  Both are memory streams of
 * wrtstor.c, so that a DataWriter and a DataReader work with them.
 *
 * How Windows arranges such data is not described anywhere, so the
 * arrangement here is one of RetroExtender's own: "RXCS", 1, the length, the
 * CRC-32 of the data, then the data by RFC 1951 (deflate), whatever algorithm
 * was asked for.  What Windows itself has compressed is refused, with an
 * error, and the other way round.
 */
#include "wrt.h"
#define WSC "Windows.Storage.Compression."
#define WSS "Windows.Storage.Streams."
WO *wrt_buffer(const void *p, DWORD n); BYTE *wrt_memof(WO *o, DWORD *n); HRESULT wrt_memput(WO *o, const void *p, DWORD n); HRESULT wrt_memmake(WO *o, int rd, int wr);     /* wrtstor.c */
HRESULT wrt_drain(void *stream, BYTE **out, DWORD *n); HRESULT wrt_opwait(void *op, int slot, void *res);           /* wrthttp.c */
static const WORD L_B[] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 }, D_B[] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
static const BYTE L_E[] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 }, D_E[] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
static DWORD crc32(const BYTE *p, DWORD n) { DWORD c = 0xFFFFFFFFUL; int k; while (n--) { c ^= *p++; for (k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320UL ^ (c >> 1) : c >> 1; } return ~c; }

/* ---- making it: matches found by a table of the last place of three letters, the fixed codes ------------------- */
typedef struct { BYTE *b; DWORD n, bits; int nb; } POUT;
static void put(POUT *o, DWORD v, int n) { o->bits |= v << o->nb; o->nb += n; while (o->nb >= 8) { o->b[o->n++] = (BYTE)o->bits; o->bits >>= 8; o->nb -= 8; } }
static void code(POUT *o, DWORD v, int n) { DWORD r = 0; int i; for (i = 0; i < n; i++) r |= (v >> i & 1) << (n - 1 - i); put(o, r, n); }       /* (codes stand with their highest bit first) */
static void letter(POUT *o, int s) { if (s < 144) code(o, 0x30 + s, 8); else if (s < 256) code(o, 0x190 + s - 144, 9); else if (s < 280) code(o, s - 256, 7); else code(o, 0xC0 + s - 280, 8); }
static DWORD pack(const BYTE *s, DWORD n, BYTE *d)           /* d: n * 9 / 8 + 16 bytes; 0: no memory */
{
    DWORD *last = (DWORD *)wrt_alloc(4096 * 4), i = 0; POUT o; if (!last) return 0;
    memset(&o, 0, sizeof o); o.b = d; put(&o, 1, 1); put(&o, 1, 2);
    while (i < n) {
        DWORD l = 0, at = 0;
        if (i + 3 <= n) { DWORD h = ((s[i] | (DWORD)s[i + 1] << 8 | (DWORD)s[i + 2] << 16) * 0x9E3779B1UL) >> 20; at = last[h]; last[h] = i + 1; if (at && i + 1 - at <= 32768) { at--; while (l < 258 && i + l < n && s[at + l] == s[i + l]) l++; } }
        if (l < 3) { letter(&o, s[i++]); continue; }
        { int k = 28, m = 29; DWORD dist = i - at; while (L_B[k] > l) k--; letter(&o, 257 + k); put(&o, l - L_B[k], L_E[k]); while (D_B[m] > dist) m--; code(&o, m, 5); put(&o, dist - D_B[m], D_E[m]); }
        i += l;
    }
    letter(&o, 256); if (o.nb) put(&o, 0, 8 - o.nb);
    wrt_free(last);
    return o.n;
}
/* ---- reading it ----------------------------------------------------------------------------------------------------- */
typedef struct { const BYTE *p, *e; BYTE *d; DWORD n, max, bits; int nb, bad; } PIN;
typedef struct { WORD count[16], sym[288]; } HUF;
static DWORD get(PIN *z, int n) { DWORD v; while (z->nb < n) { if (z->p >= z->e) { z->bad = 1; return 0; } z->bits |= (DWORD)*z->p++ << z->nb; z->nb += 8; } v = z->bits & ((1UL << n) - 1); z->bits >>= n; z->nb -= n; return v; }
static int build(HUF *h, const BYTE *len, int n) { int i, left = 1; WORD off[16]; memset(h->count, 0, sizeof h->count); for (i = 0; i < n; i++) h->count[len[i]]++; for (i = 1; i < 16; i++) { left = (left << 1) - h->count[i]; if (left < 0) return 0; } off[1] = 0; for (i = 1; i < 15; i++) off[i + 1] = (WORD)(off[i] + h->count[i]); for (i = 0; i < n; i++) if (len[i]) h->sym[off[len[i]]++] = (WORD)i; return 1; }
static int sym(PIN *z, const HUF *h) { int c = 0, first = 0, index = 0, len, k; for (len = 1; len < 16; len++) { c |= (int)get(z, 1); if (z->bad) return -1; k = h->count[len]; if (c - k < first) return h->sym[index + (c - first)]; index += k; first = (first + k) << 1; c <<= 1; } z->bad = 1; return -1; }
static void codes(PIN *z, const HUF *ll, const HUF *dd)
{
    for (;;) {
        int s = sym(z, ll); DWORD n, d; if (z->bad || s == 256) return;
        if (s < 256) { if (z->n >= z->max) { z->bad = 1; return; } z->d[z->n++] = (BYTE)s; continue; }
        s -= 257; if (s >= 29) { z->bad = 1; return; } n = L_B[s] + get(z, L_E[s]); s = sym(z, dd); if (s < 0 || s >= 30) { z->bad = 1; return; } d = D_B[s] + get(z, D_E[s]);
        if (z->bad || d > z->n || n > z->max - z->n) { z->bad = 1; return; } while (n--) { z->d[z->n] = z->d[z->n - d]; z->n++; }
    }
}
static int unpack(const BYTE *s, DWORD n, BYTE *d, DWORD max)          /* 1: exactly max bytes came out */
{
    PIN z; HUF *h = (HUF *)wrt_alloc(2 * sizeof *h); BYTE len[320]; int last, type, i; if (!h) return 0; memset(&z, 0, sizeof z); z.p = s; z.e = s + n; z.d = d; z.max = max;
    do {
        last = (int)get(&z, 1); type = (int)get(&z, 2); if (z.bad) break;
        if (type == 1) { for (i = 0; i < 288; i++) len[i] = (BYTE)(i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8); build(&h[0], len, 288); for (i = 0; i < 30; i++) len[i] = 5; build(&h[1], len, 30); codes(&z, &h[0], &h[1]); }
        else z.bad = 1;                                      /* (pack() makes no others) */
    } while (!last && !z.bad);
    wrt_free(h);
    return !z.bad && z.n == max;
}

/* ---- the classes -------------------------------------------------------------------------------------------------------- */
static HRESULT make(const char *cls, void *stream, int rd, void **out)
{
    WO *o; HRESULT hr; if (!out) return E_POINTER; *out = NULL; if (!stream) return E_POINTER; if ((o = wo_new(cls)) == NULL) return E_OUTOFMEMORY;
    if (FAILED(hr = wrt_memmake(o, rd, !rd))) { wo_rel(o); return hr; } wrt_put_o(o, rd ? "*from" : "*to", stream);
    return wo_out(o, out);
}
static HRESULT WINAPI co_make(WF *t, void *s, void **out) { (void)t; return make(WSC "Compressor", s, 0, out); }
static HRESULT WINAPI co_makex(WF *t, void *s, int alg, DWORD block, void **out) { (void)t; (void)block; if (alg < 1 || alg > 5) return E_INVALIDARG; return make(WSC "Compressor", s, 0, out); }
static HRESULT WINAPI de_make(WF *t, void *s, void **out) { (void)t; return make(WSC "Decompressor", s, 1, out); }
static HRESULT WINAPI co_finish(WF *t, void **out)
{
    void *to = wrt_get_o(t->o, "*to"), *op = NULL; DWORD n = 0, done = 0, c; BYTE *b, *d, yes = 1; WO *q; HRESULT hr = S_OK; if (!out) return E_POINTER; *out = NULL; if (!to || wrt_get_i(t->o, "*end", 0)) return WE_ILLEGAL;
    b = wrt_memof(t->o, &n); if ((d = (BYTE *)wrt_alloc(16 + n + n / 8 + 16)) == NULL) return E_OUTOFMEMORY;
    memcpy(d, "RXCS\1\0\0", 8); memcpy(d + 8, &n, 4); c = crc32(b, n); memcpy(d + 12, &c, 4); c = pack(b, n, d + 16); q = c ? wrt_buffer(d, 16 + c) : NULL; wrt_free(d); if (!q) return E_OUTOFMEMORY;
    hr = ((HRESULT (WINAPI *)(void *, void *, void **))VT(to)[6])(to, wo_def(q), &op); if (SUCCEEDED(hr)) { hr = wrt_opwait(op, 10, &done); if (op) RELEASE(op); } wo_rel(q);
    if (SUCCEEDED(hr)) wrt_put_i(t->o, "*end", 1);
    return wa_ready("Boolean", hr, &yes, out);
}
static HRESULT detach(WF *t, const char *key, void **out) { void *u = wrt_get_o(t->o, key); if (!out) return E_POINTER; *out = NULL; if (!u) return WE_ILLEGAL; ADDREF(u); *out = u; wrt_put_o(t->o, key, NULL); return S_OK; }
static HRESULT WINAPI co_detach(WF *t, void **out) { return detach(t, "*to", out); }
static HRESULT WINAPI de_detach(WF *t, void **out) { return detach(t, "*from", out); }
HRESULT wrt_decompress(WO *o)                                /* wrtstor.c, before a stream is read: a Decompressor that has not begun yet */
{
    void *from; BYTE *b = NULL, *d; DWORD n = 0, len, sum; HRESULT hr;
    if (wrt_get_i(o, "*end", 0) || (from = wrt_get_o(o, "*from")) == NULL) return S_OK;
    if (FAILED(hr = wrt_drain(from, &b, &n))) return hr; if (!n) { wrt_free(b); wrt_put_i(o, "*end", 1); return S_OK; }
    if (n < 16 || memcmp(b, "RXCS\1", 5)) { wrt_once("Decompressor: these data were not compressed by RetroExtender", ""); wrt_free(b); return HRESULT_FROM_WIN32(ERROR_INVALID_DATA); }
    memcpy(&len, b + 8, 4); memcpy(&sum, b + 12, 4);
    if (len > n * 1040UL || (d = (BYTE *)wrt_alloc(len + 1)) == NULL) hr = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
    else { hr = unpack(b + 16, n - 16, d, len) && crc32(d, len) == sum ? wrt_memput(o, d, len) : HRESULT_FROM_WIN32(ERROR_INVALID_DATA); wrt_free(d); }
    wrt_free(b); if (SUCCEEDED(hr)) wrt_put_i(o, "*end", 1);
    return hr;
}
static const WM M_COF[] = { { "CreateCompressor", (void *)co_make }, { "CreateCompressorEx", (void *)co_makex }, { NULL, NULL } };
static const WM M_CO[] = { { "FinishAsync", (void *)co_finish }, { "DetachStream", (void *)co_detach }, { NULL, NULL } };
static const WM M_DEF[] = { { "CreateDecompressor", (void *)de_make }, { NULL, NULL } };
static const WM M_DE[] = { { "DetachStream", (void *)de_detach }, { NULL, NULL } };
const WI wrt_i_comp[] = { { WSC "ICompressorFactory", M_COF, 0 }, { WSC "ICompressor", M_CO, 0 }, { WSC "IDecompressorFactory", M_DEF, 0 }, { WSC "IDecompressor", M_DE, 0 }, { NULL, NULL, 0 } };
