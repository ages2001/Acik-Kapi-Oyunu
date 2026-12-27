/*
 * rnbcrypt.c - REXNET.DLL: the ciphers and keys behind BCRYPT (CNG), on mbed TLS
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine's bcrypt_main.c keeps the CNG objects and does the hashes; for
 * encryption, signatures and key agreement it calls this table (GnuTLS in
 * Wine).  Here: AES (ECB, CBC, CFB8, GCM, CCM with 16-byte tags), 3DES (ECB,
 * CBC), RC4; RSA (PKCS #1, PSS, OAEP, raw); ECDSA and ECDH on P-256, P-384
 * and P-521; finite-field Diffie-Hellman.  DSA is answered with
 * STATUS_NOT_SUPPORTED: mbed TLS has none.
 */
#include "ntstatus.h"
#define WIN32_NO_STATUS
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <windef.h>
#include <winbase.h>
#include <winternl.h>
#include <wincrypt.h>
#include <bcrypt.h>
#include "bcrypt_internal.h"
#include "wine/debug.h"
#include "wine/unixlib.h"
#include "rnmb.h"
#include "mbedtls/aes.h"
#include "mbedtls/des.h"
#include "mbedtls/gcm.h"
#include "mbedtls/ccm.h"

WINE_DEFAULT_DEBUG_CHANNEL(bcrypt);

/* ---- symmetric --------------------------------------------------------------- */
typedef struct {
    int ready, dir, started; BYTE iv[16], tag[16]; BYTE *aad; ULONG aadlen;
    union { mbedtls_aes_context aes; mbedtls_des3_context des; mbedtls_gcm_context gcm; mbedtls_ccm_context ccm; struct { BYTE s[256]; BYTE i, j; } rc4; } u;
} SYM;
#define SYMOF(k) (*(SYM **)&(k)->private[0])

static NTSTATUS sym_get(struct key *k, int dir, SYM **out)
{
    SYM *s = SYMOF(k); int r = 0; const UCHAR *sec = k->u.s.secret; unsigned bits = k->u.s.secret_len * 8, i;
    if (s && s->ready && s->dir != dir && k->alg_id != ALG_ID_RC4) s->ready = 0;       /* the other direction: other round keys */
    if (!s) { if (!(s = calloc(1, sizeof *s))) return STATUS_NO_MEMORY; SYMOF(k) = s; }
    *out = s;
    if (s->ready) return STATUS_SUCCESS;
    if (!s->started && k->u.s.vector) memcpy(s->iv, k->u.s.vector, k->u.s.vector_len < 16 ? k->u.s.vector_len : 16);
    switch (k->alg_id) {
    case ALG_ID_AES:
        switch (k->u.s.mode) {
        case CHAIN_MODE_GCM: mbedtls_gcm_init(&s->u.gcm); r = mbedtls_gcm_setkey(&s->u.gcm, MBEDTLS_CIPHER_ID_AES, sec, bits); break;
        case CHAIN_MODE_CCM: mbedtls_ccm_init(&s->u.ccm); r = mbedtls_ccm_setkey(&s->u.ccm, MBEDTLS_CIPHER_ID_AES, sec, bits); break;
        default: mbedtls_aes_init(&s->u.aes);
                 r = dir || k->u.s.mode == CHAIN_MODE_CFB ? mbedtls_aes_setkey_enc(&s->u.aes, sec, bits) : mbedtls_aes_setkey_dec(&s->u.aes, sec, bits); break;
        }
        break;
    case ALG_ID_3DES:
        mbedtls_des3_init(&s->u.des);
        if (bits == 192) r = dir ? mbedtls_des3_set3key_enc(&s->u.des, sec) : mbedtls_des3_set3key_dec(&s->u.des, sec);
        else if (bits == 128) r = dir ? mbedtls_des3_set2key_enc(&s->u.des, sec) : mbedtls_des3_set2key_dec(&s->u.des, sec);
        else return STATUS_NOT_SUPPORTED;
        break;
    case ALG_ID_RC4: {
        BYTE j = 0, t;
        for (i = 0; i < 256; i++) s->u.rc4.s[i] = (BYTE)i;
        for (i = 0; i < 256; i++) { j = (BYTE)(j + s->u.rc4.s[i] + sec[i % k->u.s.secret_len]); t = s->u.rc4.s[i]; s->u.rc4.s[i] = s->u.rc4.s[j]; s->u.rc4.s[j] = t; }
        s->u.rc4.i = s->u.rc4.j = 0;
        break; }
    default: return STATUS_NOT_SUPPORTED;
    }
    if (r) { WARN("set key: -0x%04x\n", -r); return STATUS_INVALID_PARAMETER; }
    s->ready = 1; s->dir = dir;
    return STATUS_SUCCESS;
}
static void sym_free(struct key *k)
{
    SYM *s = SYMOF(k);
    if (!s) return;
    if (s->ready && k->alg_id == ALG_ID_AES && k->u.s.mode == CHAIN_MODE_GCM) mbedtls_gcm_free(&s->u.gcm);
    else if (s->ready && k->alg_id == ALG_ID_AES && k->u.s.mode == CHAIN_MODE_CCM) mbedtls_ccm_free(&s->u.ccm);
    free(s->aad); memset(s, 0, sizeof *s); free(s); SYMOF(k) = NULL;
}
static NTSTATUS key_symmetric_vector_reset(void *args) { sym_free(args); return STATUS_SUCCESS; }
static NTSTATUS key_symmetric_destroy(void *args) { sym_free(args); return STATUS_SUCCESS; }
static NTSTATUS key_symmetric_set_auth_data(void *args)
{
    const struct key_symmetric_set_auth_data_params *p = args; SYM *s = SYMOF(p->key);
    if (!p->auth_data) return STATUS_SUCCESS;
    if (!s) { if (!(s = calloc(1, sizeof *s))) return STATUS_NO_MEMORY; SYMOF(p->key) = s; }
    free(s->aad);
    if (!(s->aad = malloc(p->len ? p->len : 1))) return STATUS_NO_MEMORY;
    memcpy(s->aad, p->auth_data, p->len); s->aadlen = p->len;
    return STATUS_SUCCESS;
}
static NTSTATUS sym_crypt(struct key *k, int enc, const UCHAR *in, unsigned n, UCHAR *out, ULONG outlen)
{
    SYM *s; NTSTATUS st = sym_get(k, enc, &s); int r = 0; unsigned i, bs; size_t o;
    if (st) return st;
    if (outlen < n) return STATUS_BUFFER_TOO_SMALL;
    if (k->alg_id == ALG_ID_RC4) {
        BYTE *S = s->u.rc4.s, a = s->u.rc4.i, b = s->u.rc4.j, t;
        for (i = 0; i < n; i++) { a++; b = (BYTE)(b + S[a]); t = S[a]; S[a] = S[b]; S[b] = t; out[i] = in[i] ^ S[(BYTE)(S[a] + S[b])]; }
        s->u.rc4.i = a; s->u.rc4.j = b;
        return STATUS_SUCCESS;
    }
    bs = k->alg_id == ALG_ID_3DES ? 8 : 16;
    switch (k->u.s.mode) {
    case CHAIN_MODE_ECB:
        for (i = 0; !r && i + bs <= n; i += bs)
            r = bs == 8 ? mbedtls_des3_crypt_ecb(&s->u.des, in + i, out + i) : mbedtls_aes_crypt_ecb(&s->u.aes, enc ? MBEDTLS_AES_ENCRYPT : MBEDTLS_AES_DECRYPT, in + i, out + i);
        break;
    case CHAIN_MODE_CBC:
        r = bs == 8 ? mbedtls_des3_crypt_cbc(&s->u.des, enc ? MBEDTLS_DES_ENCRYPT : MBEDTLS_DES_DECRYPT, n, s->iv, in, out)
                    : mbedtls_aes_crypt_cbc(&s->u.aes, enc ? MBEDTLS_AES_ENCRYPT : MBEDTLS_AES_DECRYPT, n, s->iv, in, out);
        break;
    case CHAIN_MODE_CFB:
        if (bs == 8) return STATUS_NOT_SUPPORTED;
        r = mbedtls_aes_crypt_cfb8(&s->u.aes, enc ? MBEDTLS_AES_ENCRYPT : MBEDTLS_AES_DECRYPT, n, s->iv, in, out);
        break;
    case CHAIN_MODE_GCM:
        if (!s->started) {
            r = mbedtls_gcm_starts(&s->u.gcm, enc ? MBEDTLS_GCM_ENCRYPT : MBEDTLS_GCM_DECRYPT, k->u.s.vector, k->u.s.vector_len);
            if (!r && s->aadlen) r = mbedtls_gcm_update_ad(&s->u.gcm, s->aad, s->aadlen);
        }
        if (!r && n) r = mbedtls_gcm_update(&s->u.gcm, in, n, out, outlen, &o);
        break;
    case CHAIN_MODE_CCM:
        r = enc ? mbedtls_ccm_encrypt_and_tag(&s->u.ccm, n, k->u.s.vector, k->u.s.vector_len, s->aad, s->aadlen, in, out, s->tag, 16) : 0;
        if (!enc) {                                    /* the tag is compared by the caller: compute it */
            r = mbedtls_ccm_starts(&s->u.ccm, MBEDTLS_CCM_DECRYPT, k->u.s.vector, k->u.s.vector_len);
            if (!r) r = mbedtls_ccm_set_lengths(&s->u.ccm, s->aadlen, n, 16);
            if (!r && s->aadlen) r = mbedtls_ccm_update_ad(&s->u.ccm, s->aad, s->aadlen);
            if (!r && n) r = mbedtls_ccm_update(&s->u.ccm, in, n, out, outlen, &o);
            if (!r) r = mbedtls_ccm_finish(&s->u.ccm, s->tag, 16);
        }
        break;
    default: return STATUS_NOT_SUPPORTED;
    }
    s->started = 1;
    if (r) { WARN("cipher: -0x%04x\n", -r); return r == MBEDTLS_ERR_AES_INVALID_INPUT_LENGTH ? STATUS_INVALID_BUFFER_SIZE : STATUS_INTERNAL_ERROR; }
    return STATUS_SUCCESS;
}
static NTSTATUS key_symmetric_encrypt(void *args) { const struct key_symmetric_encrypt_params *p = args; return sym_crypt(p->key, 1, p->input, p->input_len, p->output, p->output_len); }
static NTSTATUS key_symmetric_decrypt(void *args) { const struct key_symmetric_decrypt_params *p = args; return sym_crypt(p->key, 0, p->input, p->input_len, p->output, p->output_len); }
static NTSTATUS key_symmetric_get_tag(void *args)
{
    const struct key_symmetric_get_tag_params *p = args; SYM *s; NTSTATUS st; BYTE t[16]; size_t o; int r;
    if (!SYMOF(p->key) || !SYMOF(p->key)->started) { if ((st = sym_crypt(p->key, 1, NULL, 0, NULL, 0))) return st; }
    s = SYMOF(p->key);
    if (p->len > 16) return STATUS_INVALID_PARAMETER;
    if (p->key->u.s.mode == CHAIN_MODE_CCM) { memcpy(p->tag, s->tag, p->len); return p->len == 16 ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED; }
    r = mbedtls_gcm_finish(&s->u.gcm, NULL, 0, &o, t, p->len);
    if (r) return STATUS_INTERNAL_ERROR;
    memcpy(p->tag, t, p->len);
    return STATUS_SUCCESS;
}

/* ---- asymmetric ----------------------------------------------------------------- */
typedef struct {
    int kind, priv;                                    /* 1 RSA, 2 elliptic curve, 3 Diffie-Hellman; priv: the private part is there */
    mbedtls_rsa_context rsa;
    mbedtls_ecp_group grp; mbedtls_ecp_point Q; mbedtls_mpi d;
    mbedtls_mpi P, G, Y, X;
} ASY;
#define ASYOF(k) (*(ASY **)&(k)->private[0])
static ASY *asy_new(int kind)
{
    ASY *a = calloc(1, sizeof *a);
    if (!a) return NULL;
    a->kind = kind;
    mbedtls_rsa_init(&a->rsa); mbedtls_ecp_group_init(&a->grp); mbedtls_ecp_point_init(&a->Q); mbedtls_mpi_init(&a->d);
    mbedtls_mpi_init(&a->P); mbedtls_mpi_init(&a->G); mbedtls_mpi_init(&a->Y); mbedtls_mpi_init(&a->X);
    return a;
}
static void asy_free(ASY *a)
{
    if (!a) return;
    mbedtls_rsa_free(&a->rsa); mbedtls_ecp_group_free(&a->grp); mbedtls_ecp_point_free(&a->Q); mbedtls_mpi_free(&a->d);
    mbedtls_mpi_free(&a->P); mbedtls_mpi_free(&a->G); mbedtls_mpi_free(&a->Y); mbedtls_mpi_free(&a->X);
    free(a);
}
static int kind_of(const struct key *k)
{
    switch (k->alg_id) {
    case ALG_ID_RSA: case ALG_ID_RSA_SIGN: return 1;
    case ALG_ID_ECDH: case ALG_ID_ECDH_P256: case ALG_ID_ECDH_P384: case ALG_ID_ECDH_P521:
    case ALG_ID_ECDSA: case ALG_ID_ECDSA_P256: case ALG_ID_ECDSA_P384: case ALG_ID_ECDSA_P521: return 2;
    case ALG_ID_DH: return 3;
    default: return 0;
    }
}
static mbedtls_ecp_group_id curve_of(const struct key *k)
{
    switch (k->alg_id) {
    case ALG_ID_ECDH_P256: case ALG_ID_ECDSA_P256: return MBEDTLS_ECP_DP_SECP256R1;
    case ALG_ID_ECDH_P384: case ALG_ID_ECDSA_P384: return MBEDTLS_ECP_DP_SECP384R1;
    case ALG_ID_ECDH_P521: case ALG_ID_ECDSA_P521: return MBEDTLS_ECP_DP_SECP521R1;
    default: break;
    }
    switch (k->u.a.curve_id) {
    case ECC_CURVE_P256R1: return MBEDTLS_ECP_DP_SECP256R1;
    case ECC_CURVE_P384R1: return MBEDTLS_ECP_DP_SECP384R1;
    case ECC_CURVE_P521R1: return MBEDTLS_ECP_DP_SECP521R1;
    default: return MBEDTLS_ECP_DP_NONE;
    }
}
static int is_ecdh(const struct key *k) { return k->alg_id == ALG_ID_ECDH || (k->alg_id >= ALG_ID_ECDH_P256 && k->alg_id <= ALG_ID_ECDH_P521); }
static NTSTATUS bad(const char *w, int r) { WARN("%s: -0x%04x\n", w, -r); return r == MBEDTLS_ERR_MPI_ALLOC_FAILED ? STATUS_NO_MEMORY : STATUS_INVALID_PARAMETER; }
#define RD(m, p, n) mbedtls_mpi_read_binary(&(m), (p), (n))
#define WR(m, p, n) mbedtls_mpi_write_binary(&(m), (p), (n))

static NTSTATUS key_asymmetric_generate(void *args)
{
    struct key *k = args; ASY *a; int r;
    if (ASYOF(k)) return STATUS_INVALID_HANDLE;
    if (!kind_of(k)) return STATUS_NOT_SUPPORTED;
    if (!(a = asy_new(kind_of(k)))) return STATUS_NO_MEMORY;
    if (a->kind == 1) r = mbedtls_rsa_gen_key(&a->rsa, rn_rng, NULL, k->u.a.bitlen, 65537);
    else if (a->kind == 2) { r = mbedtls_ecp_group_load(&a->grp, curve_of(k)); if (!r) r = mbedtls_ecp_gen_keypair(&a->grp, &a->d, &a->Q, rn_rng, NULL); }
    else {   /* the well-known group of that size (RFC 3526 / 7919) */
        static const BYTE p2048[] = MBEDTLS_DHM_RFC3526_MODP_2048_P_BIN, p3072[] = MBEDTLS_DHM_RFC3526_MODP_3072_P_BIN, p4096[] = MBEDTLS_DHM_RFC3526_MODP_4096_P_BIN;
        const BYTE *p = k->u.a.bitlen == 2048 ? p2048 : k->u.a.bitlen == 3072 ? p3072 : k->u.a.bitlen == 4096 ? p4096 : NULL; size_t n = k->u.a.bitlen / 8;
        if (!p) { asy_free(a); return STATUS_NOT_SUPPORTED; }
        r = RD(a->P, p, n); if (!r) r = mbedtls_mpi_lset(&a->G, 2);
        if (!r) r = mbedtls_mpi_fill_random(&a->X, n < 64 ? n : 64, rn_rng, NULL);
        if (!r) r = mbedtls_mpi_exp_mod(&a->Y, &a->G, &a->X, &a->P, NULL);
    }
    if (r) { asy_free(a); return bad("generate", r); }
    a->priv = 1; ASYOF(k) = a;
    return STATUS_SUCCESS;
}
static NTSTATUS key_asymmetric_destroy(void *args) { struct key *k = args; asy_free(ASYOF(k)); ASYOF(k) = NULL; return STATUS_SUCCESS; }

static NTSTATUS key_asymmetric_import(void *args)
{
    const struct key_asymmetric_import_params *p = args; struct key *k = p->key; int pub = p->flags & KEY_IMPORT_FLAG_PUBLIC, r; ASY *a; const UCHAR *b;
    if (!kind_of(k)) return STATUS_NOT_SUPPORTED;
    if (!(a = asy_new(kind_of(k)))) return STATUS_NO_MEMORY;
    if (a->kind == 1) {                                /* exponent, modulus [, prime 1, prime 2 ...] */
        const BCRYPT_RSAKEY_BLOB *h = (const BCRYPT_RSAKEY_BLOB *)p->buf; b = p->buf + sizeof *h;
        r = mbedtls_rsa_import_raw(&a->rsa, b + h->cbPublicExp, h->cbModulus, pub ? NULL : b + h->cbPublicExp + h->cbModulus, pub ? 0 : h->cbPrime1,
                                   pub ? NULL : b + h->cbPublicExp + h->cbModulus + h->cbPrime1, pub ? 0 : h->cbPrime2, NULL, 0, b, h->cbPublicExp);
        if (!r) r = mbedtls_rsa_complete(&a->rsa);
        k->u.a.bitlen = h->BitLength;
    } else if (a->kind == 2) {                         /* X, Y [, d] */
        const BCRYPT_ECCKEY_BLOB *h = (const BCRYPT_ECCKEY_BLOB *)p->buf; ULONG n = h->cbKey; b = p->buf + sizeof *h;
        r = mbedtls_ecp_group_load(&a->grp, curve_of(k));
        if (!r) r = RD(a->Q.MBEDTLS_PRIVATE(X), b, n);
        if (!r) r = RD(a->Q.MBEDTLS_PRIVATE(Y), b + n, n);
        if (!r) r = mbedtls_mpi_lset(&a->Q.MBEDTLS_PRIVATE(Z), 1);
        if (!r) r = mbedtls_ecp_check_pubkey(&a->grp, &a->Q);
        if (!r && !pub) r = RD(a->d, b + 2 * n, n);
    } else {                                           /* P, G [, Y [, X]] */
        ULONG n; int params = p->flags & KEY_IMPORT_FLAG_DH_PARAMETERS;
        if (params) { n = ((const BCRYPT_DH_PARAMETER_HEADER *)p->buf)->cbKeyLength; b = p->buf + sizeof(BCRYPT_DH_PARAMETER_HEADER); pub = 1; }
        else { n = ((const BCRYPT_DH_KEY_BLOB *)p->buf)->cbKey; b = p->buf + sizeof(BCRYPT_DH_KEY_BLOB); }
        r = RD(a->P, b, n); if (!r) r = RD(a->G, b + n, n);
        if (!r && !params) r = RD(a->Y, b + 2 * n, n);
        if (!r && !pub) r = RD(a->X, b + 3 * n, n);
    }
    if (r) { asy_free(a); return bad("import", r); }
    a->priv = !pub;
    asy_free(ASYOF(k)); ASYOF(k) = a;
    return STATUS_SUCCESS;
}
static NTSTATUS key_asymmetric_export(void *args)
{
    const struct key_asymmetric_export_params *p = args; struct key *k = p->key; ASY *a = ASYOF(k); int pub = p->flags & KEY_EXPORT_FLAG_PUBLIC, r = 0; UCHAR *b;
    if (!(k->u.a.flags & KEY_FLAG_FINALIZED) || !a) return STATUS_INVALID_HANDLE;
    if (!pub && !(p->flags & KEY_EXPORT_FLAG_DH_PARAMETERS) && !a->priv) return STATUS_INVALID_PARAMETER;
    if (a->kind == 1) {
        BCRYPT_RSAKEY_BLOB *h = (BCRYPT_RSAKEY_BLOB *)p->buf; int full = !pub && (p->flags & KEY_EXPORT_FLAG_RSA_FULL);
        mbedtls_mpi N, P, Q, D, E, DP, DQ, QP; ULONG n, f, e;
        mbedtls_mpi_init(&N); mbedtls_mpi_init(&P); mbedtls_mpi_init(&Q); mbedtls_mpi_init(&D); mbedtls_mpi_init(&E); mbedtls_mpi_init(&DP); mbedtls_mpi_init(&DQ); mbedtls_mpi_init(&QP);
        r = pub ? mbedtls_rsa_export(&a->rsa, &N, NULL, NULL, NULL, &E) : mbedtls_rsa_export(&a->rsa, &N, &P, &Q, &D, &E);
        if (!r && full) r = mbedtls_rsa_export_crt(&a->rsa, &DP, &DQ, &QP);
        n = (ULONG)mbedtls_mpi_size(&N); e = (ULONG)mbedtls_mpi_size(&E); f = pub ? 0 : (ULONG)mbedtls_mpi_size(&P);
        *p->ret_len = sizeof *h + e + n + (pub ? 0 : 2 * f) + (full ? 3 * f + n : 0);
        if (!r && p->buf && p->len >= *p->ret_len) {
            h->Magic = pub ? BCRYPT_RSAPUBLIC_MAGIC : full ? BCRYPT_RSAFULLPRIVATE_MAGIC : BCRYPT_RSAPRIVATE_MAGIC;
            h->BitLength = (ULONG)mbedtls_mpi_bitlen(&N); h->cbPublicExp = e; h->cbModulus = n; h->cbPrime1 = f; h->cbPrime2 = f;
            b = (UCHAR *)(h + 1);
            r = WR(E, b, e); b += e; if (!r) r = WR(N, b, n); b += n;
            if (!r && !pub) { r = WR(P, b, f); b += f; if (!r) r = WR(Q, b, f); b += f; }
            if (!r && full) { r = WR(DP, b, f); b += f; if (!r) r = WR(DQ, b, f); b += f; if (!r) r = WR(QP, b, f); b += f; if (!r) r = WR(D, b, n); }
        }
        mbedtls_mpi_free(&N); mbedtls_mpi_free(&P); mbedtls_mpi_free(&Q); mbedtls_mpi_free(&D); mbedtls_mpi_free(&E); mbedtls_mpi_free(&DP); mbedtls_mpi_free(&DQ); mbedtls_mpi_free(&QP);
    } else if (a->kind == 2) {
        BCRYPT_ECCKEY_BLOB *h = (BCRYPT_ECCKEY_BLOB *)p->buf; ULONG n = (ULONG)((a->grp.pbits + 7) / 8); int dh = is_ecdh(k);
        *p->ret_len = sizeof *h + n * (pub ? 2 : 3);
        if (p->buf && p->len >= *p->ret_len) {
            if (n == 32) h->dwMagic = dh ? (pub ? BCRYPT_ECDH_PUBLIC_P256_MAGIC : BCRYPT_ECDH_PRIVATE_P256_MAGIC) : (pub ? BCRYPT_ECDSA_PUBLIC_P256_MAGIC : BCRYPT_ECDSA_PRIVATE_P256_MAGIC);
            else if (n == 48) h->dwMagic = dh ? (pub ? BCRYPT_ECDH_PUBLIC_P384_MAGIC : BCRYPT_ECDH_PRIVATE_P384_MAGIC) : (pub ? BCRYPT_ECDSA_PUBLIC_P384_MAGIC : BCRYPT_ECDSA_PRIVATE_P384_MAGIC);
            else h->dwMagic = dh ? (pub ? BCRYPT_ECDH_PUBLIC_P521_MAGIC : BCRYPT_ECDH_PRIVATE_P521_MAGIC) : (pub ? BCRYPT_ECDSA_PUBLIC_P521_MAGIC : BCRYPT_ECDSA_PRIVATE_P521_MAGIC);
            h->cbKey = n; b = (UCHAR *)(h + 1);
            r = WR(a->Q.MBEDTLS_PRIVATE(X), b, n); if (!r) r = WR(a->Q.MBEDTLS_PRIVATE(Y), b + n, n); if (!r && !pub) r = WR(a->d, b + 2 * n, n);
        }
    } else {
        ULONG n = (k->u.a.bitlen + 7) / 8, cnt = (p->flags & KEY_EXPORT_FLAG_DH_PARAMETERS) ? 2 : pub ? 3 : 4, hs = cnt == 2 ? sizeof(BCRYPT_DH_PARAMETER_HEADER) : sizeof(BCRYPT_DH_KEY_BLOB);
        *p->ret_len = hs + cnt * n;
        if (cnt == 2 && p->len < *p->ret_len) return STATUS_BUFFER_TOO_SMALL;
        if (p->buf && p->len >= *p->ret_len) {
            if (cnt == 2) { BCRYPT_DH_PARAMETER_HEADER *h = (BCRYPT_DH_PARAMETER_HEADER *)p->buf; h->cbLength = *p->ret_len; h->dwMagic = BCRYPT_DH_PARAMETERS_MAGIC; h->cbKeyLength = n; }
            else { BCRYPT_DH_KEY_BLOB *h = (BCRYPT_DH_KEY_BLOB *)p->buf; h->dwMagic = pub ? BCRYPT_DH_PUBLIC_MAGIC : BCRYPT_DH_PRIVATE_MAGIC; h->cbKey = n; }
            b = p->buf + hs;
            r = WR(a->P, b, n); if (!r) r = WR(a->G, b + n, n); if (!r && cnt > 2) r = WR(a->Y, b + 2 * n, n); if (!r && cnt > 3) r = WR(a->X, b + 3 * n, n);
        }
    }
    return r ? bad("export", r) : STATUS_SUCCESS;
}
static NTSTATUS key_asymmetric_duplicate(void *args)
{   /* through the key's own blob */
    const struct key_asymmetric_duplicate_params *p = args; ASY *a = ASYOF(p->key_orig); ULONG n = 0; NTSTATUS st; UCHAR *b;
    ULONG fl = !a ? 0 : a->priv ? 0 : (a->kind == 3 && !mbedtls_mpi_cmp_int(&a->Y, 0)) ? KEY_EXPORT_FLAG_DH_PARAMETERS : KEY_EXPORT_FLAG_PUBLIC;
    struct key_asymmetric_export_params ex = { p->key_orig, fl, NULL, 0, &n }; struct key_asymmetric_import_params im;
    if (!a) return STATUS_INVALID_HANDLE;
    ASYOF(p->key_copy) = NULL;
    st = key_asymmetric_export(&ex);
    if (st && st != STATUS_BUFFER_TOO_SMALL) return st;
    if (!(b = malloc(n))) return STATUS_NO_MEMORY;
    ex.buf = b; ex.len = n;
    if (!(st = key_asymmetric_export(&ex))) {
        im.key = p->key_copy; im.buf = b; im.len = n;
        im.flags = fl == KEY_EXPORT_FLAG_PUBLIC ? KEY_IMPORT_FLAG_PUBLIC : fl ? KEY_IMPORT_FLAG_DH_PARAMETERS : 0;
        st = key_asymmetric_import(&im);
    }
    memset(b, 0, n); free(b);
    return st;
}

static mbedtls_md_type_t md_of(const WCHAR *n)
{
    static const struct { const WCHAR *n; mbedtls_md_type_t t; } M[] = {
        { L"SHA1", MBEDTLS_MD_SHA1 }, { L"SHA256", MBEDTLS_MD_SHA256 }, { L"SHA384", MBEDTLS_MD_SHA384 }, { L"SHA512", MBEDTLS_MD_SHA512 }, { L"MD5", MBEDTLS_MD_MD5 } };
    int i;
    for (i = 0; n && i < 5; i++) if (!lstrcmpiW(n, M[i].n)) return M[i].t;
    return MBEDTLS_MD_NONE;
}
static NTSTATUS key_asymmetric_verify(void *args)
{
    const struct key_asymmetric_verify_params *p = args; ASY *a = ASYOF(p->key); int r;
    if (!a) return STATUS_INVALID_HANDLE;
    if (a->kind == 1) {
        if (p->signature_len != mbedtls_rsa_get_len(&a->rsa)) return STATUS_INVALID_SIGNATURE;
        if (p->flags & BCRYPT_PAD_PSS) {
            const BCRYPT_PSS_PADDING_INFO *i = p->padding; mbedtls_md_type_t m = md_of(i ? i->pszAlgId : NULL);
            if (m == MBEDTLS_MD_NONE) return STATUS_INVALID_PARAMETER;
            r = mbedtls_rsa_rsassa_pss_verify_ext(&a->rsa, m, p->hash_len, p->hash, m, i->cbSalt == (ULONG)-1 ? MBEDTLS_RSA_SALT_LEN_ANY : (int)i->cbSalt, p->signature);
        } else if (p->flags & BCRYPT_PAD_PKCS1) {
            const BCRYPT_PKCS1_PADDING_INFO *i = p->padding;
            if (!i) return STATUS_INVALID_PARAMETER;
            if (i->pszAlgId && md_of(i->pszAlgId) == MBEDTLS_MD_NONE) return STATUS_NOT_SUPPORTED;
            r = mbedtls_rsa_rsassa_pkcs1_v15_verify(&a->rsa, md_of(i->pszAlgId), p->hash_len, p->hash, p->signature);
        } else return STATUS_INVALID_PARAMETER;
    } else if (a->kind == 2) {
        mbedtls_mpi R, S; ULONG n = (ULONG)((a->grp.nbits + 7) / 8);
        if (p->signature_len != 2 * n) return STATUS_INVALID_SIGNATURE;
        mbedtls_mpi_init(&R); mbedtls_mpi_init(&S);
        r = RD(R, p->signature, n); if (!r) r = RD(S, p->signature + n, n);
        if (!r) r = mbedtls_ecdsa_verify(&a->grp, p->hash, p->hash_len, &a->Q, &R, &S);
        mbedtls_mpi_free(&R); mbedtls_mpi_free(&S);
    } else return STATUS_NOT_SUPPORTED;
    return r ? STATUS_INVALID_SIGNATURE : STATUS_SUCCESS;
}
static NTSTATUS key_asymmetric_sign(void *args)
{
    const struct key_asymmetric_sign_params *p = args; ASY *a = ASYOF(p->key); int r; ULONG n;
    if (!a || !a->priv) return STATUS_INVALID_PARAMETER;
    if (a->kind == 1) {
        *p->ret_len = n = (ULONG)mbedtls_rsa_get_len(&a->rsa);
        if (!p->output) return STATUS_SUCCESS;
        if (p->output_len < n) return STATUS_BUFFER_TOO_SMALL;
        if (p->flags & BCRYPT_PAD_PSS) {
            const BCRYPT_PSS_PADDING_INFO *i = p->padding; mbedtls_md_type_t m = md_of(i ? i->pszAlgId : NULL);
            if (m == MBEDTLS_MD_NONE) return STATUS_INVALID_PARAMETER;
            mbedtls_rsa_set_padding(&a->rsa, MBEDTLS_RSA_PKCS_V21, m);
            r = mbedtls_rsa_rsassa_pss_sign_ext(&a->rsa, rn_rng, NULL, m, p->input_len, p->input, (int)i->cbSalt, p->output);
            mbedtls_rsa_set_padding(&a->rsa, MBEDTLS_RSA_PKCS_V15, MBEDTLS_MD_NONE);
        } else if (p->flags & BCRYPT_PAD_PKCS1) {
            const BCRYPT_PKCS1_PADDING_INFO *i = p->padding;
            r = mbedtls_rsa_rsassa_pkcs1_v15_sign(&a->rsa, rn_rng, NULL, md_of(i ? i->pszAlgId : NULL), p->input_len, p->input, p->output);
        } else return STATUS_INVALID_PARAMETER;
    } else if (a->kind == 2) {
        mbedtls_mpi R, S; n = (ULONG)((a->grp.nbits + 7) / 8);
        *p->ret_len = 2 * n;
        if (!p->output) return STATUS_SUCCESS;
        if (p->output_len < 2 * n) return STATUS_BUFFER_TOO_SMALL;
        mbedtls_mpi_init(&R); mbedtls_mpi_init(&S);
        r = mbedtls_ecdsa_sign(&a->grp, &R, &S, &a->d, p->input, p->input_len, rn_rng, NULL);
        if (!r) r = WR(R, p->output, n);
        if (!r) r = WR(S, p->output + n, n);
        mbedtls_mpi_free(&R); mbedtls_mpi_free(&S);
    } else return STATUS_NOT_SUPPORTED;
    return r ? bad("sign", r) : STATUS_SUCCESS;
}
static NTSTATUS key_asymmetric_encrypt(void *args)
{
    const struct key_asymmetric_encrypt_params *p = args; ASY *a = ASYOF(p->key); ULONG n; int r;
    if (!a || a->kind != 1) return STATUS_NOT_SUPPORTED;
    *p->ret_len = n = (ULONG)mbedtls_rsa_get_len(&a->rsa);
    if (!p->output) return STATUS_SUCCESS;
    if (p->output_len < n) return STATUS_BUFFER_TOO_SMALL;
    if (p->flags & BCRYPT_PAD_OAEP) {
        const BCRYPT_OAEP_PADDING_INFO *i = p->padding; mbedtls_md_type_t m = md_of(i ? i->pszAlgId : NULL);
        if (m == MBEDTLS_MD_NONE) return STATUS_INVALID_PARAMETER;
        mbedtls_rsa_set_padding(&a->rsa, MBEDTLS_RSA_PKCS_V21, m);
        r = mbedtls_rsa_rsaes_oaep_encrypt(&a->rsa, rn_rng, NULL, i->pbLabel, i->cbLabel, p->input_len, p->input, p->output);
        mbedtls_rsa_set_padding(&a->rsa, MBEDTLS_RSA_PKCS_V15, MBEDTLS_MD_NONE);
    } else if (p->flags & BCRYPT_PAD_PKCS1) r = mbedtls_rsa_rsaes_pkcs1_v15_encrypt(&a->rsa, rn_rng, NULL, p->input_len, p->input, p->output);
    else { if (p->input_len != n) return STATUS_INVALID_PARAMETER; r = mbedtls_rsa_public(&a->rsa, p->input, p->output); }
    return r ? bad("encrypt", r) : STATUS_SUCCESS;
}
static NTSTATUS key_asymmetric_decrypt(void *args)
{
    const struct key_asymmetric_decrypt_params *p = args; ASY *a = ASYOF(p->key); size_t n, o = 0; int r; BYTE *t;
    if (!a || a->kind != 1 || !a->priv) return STATUS_NOT_SUPPORTED;
    n = mbedtls_rsa_get_len(&a->rsa);
    if (p->input_len != n) return STATUS_INVALID_PARAMETER;
    if (!(t = malloc(n))) return STATUS_NO_MEMORY;
    if (p->flags & BCRYPT_PAD_OAEP) {
        const BCRYPT_OAEP_PADDING_INFO *i = p->padding; mbedtls_md_type_t m = md_of(i ? i->pszAlgId : NULL);
        if (m == MBEDTLS_MD_NONE) { free(t); return STATUS_INVALID_PARAMETER; }
        mbedtls_rsa_set_padding(&a->rsa, MBEDTLS_RSA_PKCS_V21, m);
        r = mbedtls_rsa_rsaes_oaep_decrypt(&a->rsa, rn_rng, NULL, i->pbLabel, i->cbLabel, &o, p->input, t, n);
        mbedtls_rsa_set_padding(&a->rsa, MBEDTLS_RSA_PKCS_V15, MBEDTLS_MD_NONE);
    } else if (p->flags & BCRYPT_PAD_PKCS1) r = mbedtls_rsa_rsaes_pkcs1_v15_decrypt(&a->rsa, rn_rng, NULL, &o, p->input, t, n);
    else { r = mbedtls_rsa_private(&a->rsa, rn_rng, NULL, p->input, t); o = n; }
    if (!r) { *p->ret_len = (ULONG)o; if (p->output) { if (p->output_len < o) r = 1; else memcpy(p->output, t, o); } }
    memset(t, 0, n); free(t);
    return r == 1 ? STATUS_BUFFER_TOO_SMALL : r ? STATUS_DECRYPTION_FAILED : STATUS_SUCCESS;
}
/* the shared secret, big-endian, at the length of the key */
static NTSTATUS key_asymmetric_derive_key(void *args)
{
    const struct key_asymmetric_derive_key_params *p = args; ASY *a = ASYOF(p->privkey), *b = ASYOF(p->pubkey); mbedtls_mpi z; ULONG n; int r;
    if (!a || !b || !a->priv || a->kind != b->kind || a->kind == 1) return STATUS_INVALID_PARAMETER;
    n = a->kind == 2 ? (ULONG)((a->grp.pbits + 7) / 8) : (ULONG)mbedtls_mpi_size(&a->P);
    *p->ret_len = n;
    if (!p->output) return STATUS_SUCCESS;
    if (p->output_len < n) return STATUS_BUFFER_TOO_SMALL;
    mbedtls_mpi_init(&z);
    r = a->kind == 2 ? mbedtls_ecdh_compute_shared(&a->grp, &z, &b->Q, &a->d, rn_rng, NULL) : mbedtls_mpi_exp_mod(&z, &b->Y, &a->X, &a->P, NULL);
    if (!r) r = WR(z, p->output, n);
    mbedtls_mpi_free(&z);
    return r ? bad("agreement", r) : STATUS_SUCCESS;
}
static NTSTATUS process_attach(void *args) { return STATUS_SUCCESS; }
static NTSTATUS process_detach(void *args) { return STATUS_SUCCESS; }

const unixlib_entry_t rn_bcrypt_funcs[] = {            /* in the order of enum key_funcs */
    process_attach, process_detach, key_symmetric_vector_reset, key_symmetric_set_auth_data, key_symmetric_encrypt,
    key_symmetric_decrypt, key_symmetric_get_tag, key_symmetric_destroy, key_asymmetric_generate, key_asymmetric_decrypt,
    key_asymmetric_encrypt, key_asymmetric_duplicate, key_asymmetric_sign, key_asymmetric_verify, key_asymmetric_destroy,
    key_asymmetric_export, key_asymmetric_import, key_asymmetric_derive_key
};
C_ASSERT(sizeof rn_bcrypt_funcs / sizeof rn_bcrypt_funcs[0] == unix_funcs_count);
