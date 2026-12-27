/*
 * rexhash.h - compact MD5 / SHA-1 / SHA-256 / SHA-384 / SHA-512 for the
 * REXSHIM bcrypt layer (Windows 2000 / XP have no CNG; the CryptoAPI of 2000
 * and XP before SP3 has no SHA-2 at all).
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Header-only, C89, no CRT beyond memcpy/memset.  Tested against the FIPS
 * 180-4 / RFC 1321 vectors by build/test_hash.c.
 */
#ifndef REXHASH_H
#define REXHASH_H

#include <string.h>

#define RXH_MD5    1
#define RXH_SHA1   2
#define RXH_SHA256 3
#define RXH_SHA384 4
#define RXH_SHA512 5

typedef unsigned int rxh_u32;
#if defined(_MSC_VER) || defined(__WATCOMC__)
typedef unsigned __int64 rxh_u64;
#else
typedef unsigned long long rxh_u64;
#endif

typedef struct {
    int alg;
    rxh_u32 h32[8];
    rxh_u64 h64[8];
    rxh_u64 total;               /* bytes */
    unsigned char buf[128];
    unsigned int used;
} RXH_CTX;

static unsigned int rxh_size(int alg)
{
    switch (alg) {
    case RXH_MD5: return 16; case RXH_SHA1: return 20; case RXH_SHA256: return 32;
    case RXH_SHA384: return 48; case RXH_SHA512: return 64;
    }
    return 0;
}
static unsigned int rxh_block(int alg) { return alg >= RXH_SHA384 ? 128u : 64u; }

#define RXH_ROL(x, n) (((x) << (n)) | ((x) >> (32 - (n))))
#define RXH_ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))
#define RXH_ROR64(x, n) (((x) >> (n)) | ((x) << (64 - (n))))

static rxh_u32 rxh_be32(const unsigned char *p)
{ return ((rxh_u32)p[0] << 24) | ((rxh_u32)p[1] << 16) | ((rxh_u32)p[2] << 8) | p[3]; }
static rxh_u32 rxh_le32(const unsigned char *p)
{ return ((rxh_u32)p[3] << 24) | ((rxh_u32)p[2] << 16) | ((rxh_u32)p[1] << 8) | p[0]; }
static rxh_u64 rxh_be64(const unsigned char *p)
{ return ((rxh_u64)rxh_be32(p) << 32) | rxh_be32(p + 4); }

static void rxh_md5_block(rxh_u32 *h, const unsigned char *p)
{
    static const rxh_u32 K[64] = {
        0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,
        0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
        0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,
        0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
        0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,
        0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
        0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,
        0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391 };
    static const unsigned char R[64] = {
        7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22, 5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
        4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23, 6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21 };
    rxh_u32 w[16], a = h[0], b = h[1], c = h[2], d = h[3], f, t; int i, g;
    for (i = 0; i < 16; i++) w[i] = rxh_le32(p + 4 * i);
    for (i = 0; i < 64; i++) {
        if (i < 16)      { f = (b & c) | (~b & d); g = i; }
        else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) & 15; }
        else if (i < 48) { f = b ^ c ^ d;          g = (3 * i + 5) & 15; }
        else             { f = c ^ (b | ~d);       g = (7 * i) & 15; }
        t = d; d = c; c = b;
        f = a + f + K[i] + w[g];
        b = b + RXH_ROL(f, R[i]);
        a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
}

static void rxh_sha1_block(rxh_u32 *h, const unsigned char *p)
{
    rxh_u32 w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f, k, t; int i;
    for (i = 0; i < 16; i++) w[i] = rxh_be32(p + 4 * i);
    for (i = 16; i < 80; i++) { t = w[i-3] ^ w[i-8] ^ w[i-14] ^ w[i-16]; w[i] = RXH_ROL(t, 1); }
    for (i = 0; i < 80; i++) {
        if (i < 20)      { f = (b & c) | (~b & d);          k = 0x5A827999; }
        else if (i < 40) { f = b ^ c ^ d;                   k = 0x6ED9EBA1; }
        else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
        else             { f = b ^ c ^ d;                   k = 0xCA62C1D6; }
        t = RXH_ROL(a, 5) + f + e + k + w[i];
        e = d; d = c; c = RXH_ROL(b, 30); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}

static void rxh_sha256_block(rxh_u32 *h, const unsigned char *p)
{
    static const rxh_u32 K[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
    rxh_u32 w[64], s[8], t1, t2; int i;
    for (i = 0; i < 16; i++) w[i] = rxh_be32(p + 4 * i);
    for (i = 16; i < 64; i++) {
        rxh_u32 s0 = RXH_ROR(w[i-15], 7) ^ RXH_ROR(w[i-15], 18) ^ (w[i-15] >> 3);
        rxh_u32 s1 = RXH_ROR(w[i-2], 17) ^ RXH_ROR(w[i-2], 19) ^ (w[i-2] >> 10);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    for (i = 0; i < 8; i++) s[i] = h[i];
    for (i = 0; i < 64; i++) {
        t1 = s[7] + (RXH_ROR(s[4], 6) ^ RXH_ROR(s[4], 11) ^ RXH_ROR(s[4], 25))
           + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
        t2 = (RXH_ROR(s[0], 2) ^ RXH_ROR(s[0], 13) ^ RXH_ROR(s[0], 22))
           + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
        s[7] = s[6]; s[6] = s[5]; s[5] = s[4]; s[4] = s[3] + t1;
        s[3] = s[2]; s[2] = s[1]; s[1] = s[0]; s[0] = t1 + t2;
    }
    for (i = 0; i < 8; i++) h[i] += s[i];
}

#define RXH_K64(hi, lo) (((rxh_u64)(hi) << 32) | (rxh_u64)(lo))
static void rxh_sha512_block(rxh_u64 *h, const unsigned char *p)
{
    static const rxh_u32 KK[160] = {
        0x428a2f98,0xd728ae22,0x71374491,0x23ef65cd,0xb5c0fbcf,0xec4d3b2f,0xe9b5dba5,0x8189dbbc,
        0x3956c25b,0xf348b538,0x59f111f1,0xb605d019,0x923f82a4,0xaf194f9b,0xab1c5ed5,0xda6d8118,
        0xd807aa98,0xa3030242,0x12835b01,0x45706fbe,0x243185be,0x4ee4b28c,0x550c7dc3,0xd5ffb4e2,
        0x72be5d74,0xf27b896f,0x80deb1fe,0x3b1696b1,0x9bdc06a7,0x25c71235,0xc19bf174,0xcf692694,
        0xe49b69c1,0x9ef14ad2,0xefbe4786,0x384f25e3,0x0fc19dc6,0x8b8cd5b5,0x240ca1cc,0x77ac9c65,
        0x2de92c6f,0x592b0275,0x4a7484aa,0x6ea6e483,0x5cb0a9dc,0xbd41fbd4,0x76f988da,0x831153b5,
        0x983e5152,0xee66dfab,0xa831c66d,0x2db43210,0xb00327c8,0x98fb213f,0xbf597fc7,0xbeef0ee4,
        0xc6e00bf3,0x3da88fc2,0xd5a79147,0x930aa725,0x06ca6351,0xe003826f,0x14292967,0x0a0e6e70,
        0x27b70a85,0x46d22ffc,0x2e1b2138,0x5c26c926,0x4d2c6dfc,0x5ac42aed,0x53380d13,0x9d95b3df,
        0x650a7354,0x8baf63de,0x766a0abb,0x3c77b2a8,0x81c2c92e,0x47edaee6,0x92722c85,0x1482353b,
        0xa2bfe8a1,0x4cf10364,0xa81a664b,0xbc423001,0xc24b8b70,0xd0f89791,0xc76c51a3,0x0654be30,
        0xd192e819,0xd6ef5218,0xd6990624,0x5565a910,0xf40e3585,0x5771202a,0x106aa070,0x32bbd1b8,
        0x19a4c116,0xb8d2d0c8,0x1e376c08,0x5141ab53,0x2748774c,0xdf8eeb99,0x34b0bcb5,0xe19b48a8,
        0x391c0cb3,0xc5c95a63,0x4ed8aa4a,0xe3418acb,0x5b9cca4f,0x7763e373,0x682e6ff3,0xd6b2b8a3,
        0x748f82ee,0x5defb2fc,0x78a5636f,0x43172f60,0x84c87814,0xa1f0ab72,0x8cc70208,0x1a6439ec,
        0x90befffa,0x23631e28,0xa4506ceb,0xde82bde9,0xbef9a3f7,0xb2c67915,0xc67178f2,0xe372532b,
        0xca273ece,0xea26619c,0xd186b8c7,0x21c0c207,0xeada7dd6,0xcde0eb1e,0xf57d4f7f,0xee6ed178,
        0x06f067aa,0x72176fba,0x0a637dc5,0xa2c898a6,0x113f9804,0xbef90dae,0x1b710b35,0x131c471b,
        0x28db77f5,0x23047d84,0x32caab7b,0x40c72493,0x3c9ebe0a,0x15c9bebc,0x431d67c4,0x9c100d4c,
        0x4cc5d4be,0xcb3e42b6,0x597f299c,0xfc657e2a,0x5fcb6fab,0x3ad6faec,0x6c44198c,0x4a475817 };
    rxh_u64 w[80], s[8], t1, t2; int i;
    for (i = 0; i < 16; i++) w[i] = rxh_be64(p + 8 * i);
    for (i = 16; i < 80; i++) {
        rxh_u64 s0 = RXH_ROR64(w[i-15], 1) ^ RXH_ROR64(w[i-15], 8) ^ (w[i-15] >> 7);
        rxh_u64 s1 = RXH_ROR64(w[i-2], 19) ^ RXH_ROR64(w[i-2], 61) ^ (w[i-2] >> 6);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    for (i = 0; i < 8; i++) s[i] = h[i];
    for (i = 0; i < 80; i++) {
        rxh_u64 k = RXH_K64(KK[2 * i], KK[2 * i + 1]);
        t1 = s[7] + (RXH_ROR64(s[4], 14) ^ RXH_ROR64(s[4], 18) ^ RXH_ROR64(s[4], 41))
           + ((s[4] & s[5]) ^ (~s[4] & s[6])) + k + w[i];
        t2 = (RXH_ROR64(s[0], 28) ^ RXH_ROR64(s[0], 34) ^ RXH_ROR64(s[0], 39))
           + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
        s[7] = s[6]; s[6] = s[5]; s[5] = s[4]; s[4] = s[3] + t1;
        s[3] = s[2]; s[2] = s[1]; s[1] = s[0]; s[0] = t1 + t2;
    }
    for (i = 0; i < 8; i++) h[i] += s[i];
}

static void rxh_init(RXH_CTX *c, int alg)
{
    static const rxh_u32 i256[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                                     0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
    static const rxh_u32 i512[16] = { 0x6a09e667,0xf3bcc908,0xbb67ae85,0x84caa73b,0x3c6ef372,0xfe94f82b,
                                      0xa54ff53a,0x5f1d36f1,0x510e527f,0xade682d1,0x9b05688c,0x2b3e6c1f,
                                      0x1f83d9ab,0xfb41bd6b,0x5be0cd19,0x137e2179 };
    static const rxh_u32 i384[16] = { 0xcbbb9d5d,0xc1059ed8,0x629a292a,0x367cd507,0x9159015a,0x3070dd17,
                                      0x152fecd8,0xf70e5939,0x67332667,0xffc00b31,0x8eb44a87,0x68581511,
                                      0xdb0c2e0d,0x64f98fa7,0x47b5481d,0xbefa4fa4 };
    int i;
    memset(c, 0, sizeof *c);
    c->alg = alg;
    switch (alg) {
    case RXH_MD5:
        c->h32[0] = 0x67452301; c->h32[1] = 0xefcdab89; c->h32[2] = 0x98badcfe; c->h32[3] = 0x10325476; break;
    case RXH_SHA1:
        c->h32[0] = 0x67452301; c->h32[1] = 0xefcdab89; c->h32[2] = 0x98badcfe; c->h32[3] = 0x10325476;
        c->h32[4] = 0xc3d2e1f0; break;
    case RXH_SHA256:
        for (i = 0; i < 8; i++) c->h32[i] = i256[i];
        break;
    case RXH_SHA384:
        for (i = 0; i < 8; i++) c->h64[i] = RXH_K64(i384[2 * i], i384[2 * i + 1]);
        break;
    case RXH_SHA512:
        for (i = 0; i < 8; i++) c->h64[i] = RXH_K64(i512[2 * i], i512[2 * i + 1]);
        break;
    }
}

static void rxh_block_fn(RXH_CTX *c, const unsigned char *p)
{
    switch (c->alg) {
    case RXH_MD5: rxh_md5_block(c->h32, p); break;
    case RXH_SHA1: rxh_sha1_block(c->h32, p); break;
    case RXH_SHA256: rxh_sha256_block(c->h32, p); break;
    default: rxh_sha512_block(c->h64, p); break;
    }
}

static void rxh_update(RXH_CTX *c, const unsigned char *p, unsigned long n)
{
    unsigned int bs = rxh_block(c->alg);
    c->total += n;
    while (n) {
        unsigned int take = bs - c->used;
        if (take > n) take = (unsigned int)n;
        memcpy(c->buf + c->used, p, take);
        c->used += take; p += take; n -= take;
        if (c->used == bs) { rxh_block_fn(c, c->buf); c->used = 0; }
    }
}

static void rxh_final(RXH_CTX *c, unsigned char *out)
{
    unsigned int bs = rxh_block(c->alg), lenb = bs == 128 ? 16 : 8, i, n = rxh_size(c->alg);
    rxh_u64 bits = c->total * 8;
    unsigned char pad = 0x80;
    rxh_u64 tot = c->total;
    rxh_update(c, &pad, 1);
    pad = 0;
    while (c->used != bs - lenb) rxh_update(c, &pad, 1);
    {
        unsigned char L[16];
        memset(L, 0, sizeof L);
        for (i = 0; i < 8; i++) {
            if (c->alg == RXH_MD5) L[i] = (unsigned char)(bits >> (8 * i));
            else L[lenb - 1 - i] = (unsigned char)(bits >> (8 * i));
        }
        rxh_update(c, L, lenb);
    }
    c->total = tot;
    for (i = 0; i < n; i++) {
        if (c->alg == RXH_MD5) out[i] = (unsigned char)(c->h32[i / 4] >> (8 * (i % 4)));
        else if (c->alg <= RXH_SHA256) out[i] = (unsigned char)(c->h32[i / 4] >> (24 - 8 * (i % 4)));
        else out[i] = (unsigned char)(c->h64[i / 8] >> (56 - 8 * (i % 8)));
    }
}

#endif /* REXHASH_H */
