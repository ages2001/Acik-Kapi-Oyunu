/*
 * rncrypt.c - REXNET.DLL: root certificates, PKCS #12 files, SChannel's certificate check
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Root certificates.  The "Root" store of a user is what the registry holds
 * under SOFTWARE\Microsoft\SystemCertificates\Root (HKEY_CURRENT_USER and
 * HKEY_LOCAL_MACHINE: certificates a user, a program or an administrator
 * added) and Mozilla's list, which REXNET.DLL carries as a resource
 * (tools/mkroots.py) and shows as a store of its own in that collection
 * (rn_root_store, called by crypt32's CRYPT_SysOpenStoreW).  Mozilla trusts
 * some roots only for certificates issued before a date; the date is kept as
 * the root's CERT_NOT_BEFORE_FILETIME_PROP_ID and looked at by the chain
 * check (rn_root_distrusts).  Behind Mozilla's are Microsoft's own roots and
 * those of the companies that sold certificates for signing programs
 * (tools/msroots.py): every Windows knows them, and WinVerifyTrust needs them.
 * The latter count for signed programs and time stamps only
 * (CERT_ENHKEY_USAGE_PROP_ID), never for a web server.
 *
 * PKCS #12 (PFXImportCertStore): the files Windows, OpenSSL and browsers
 * write - RC2-40, 3DES and AES (PBES2) - with an RSA key.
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
#define SECURITY_WIN32
#include <sspi.h>
#include <schannel.h>
#include "crypt32_private.h"
#include "wine/debug.h"
#include "wine/unixlib.h"
#include "rnmb.h"
#include "mbedtls/asn1.h"
#include "mbedtls/oid.h"
#include "mbedtls/md.h"
#include "mbedtls/pkcs12.h"
#include "mbedtls/pkcs5.h"

WINE_DEFAULT_DEBUG_CHANNEL(crypt);

extern HINSTANCE rn_instance;                          /* rnmain.c */

#ifndef CERT_NOT_BEFORE_FILETIME_PROP_ID
#define CERT_NOT_BEFORE_FILETIME_PROP_ID 126
#endif

/* ---- the built-in root certificates ------------------------------------------ */
HCERTSTORE rn_root_store(void)
{
    static HCERTSTORE store; static LONG lock;
    HRSRC r; HGLOBAL g; const DWORD *p; DWORD n, i, total;
    while (InterlockedExchange(&lock, 1)) Sleep(1);
    if (!store && (r = FindResourceA(rn_instance, "ROOTS", (LPCSTR)RT_RCDATA)) && (g = LoadResource(rn_instance, r)) && (p = LockResource(g)) && p[0] == 0x31524E52) {
        HCERTSTORE s = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, CERT_STORE_CREATE_NEW_FLAG, NULL);
        total = p[1]; p += 2;
        for (i = 0; s && i < total; i++, p += 2 + (n + 3) / 4) {
            PCCERT_CONTEXT c = NULL;
            n = p[0];
            if (!CertAddEncodedCertificateToStore(s, X509_ASN_ENCODING, (const BYTE *)(p + 2), n, CERT_STORE_ADD_ALWAYS, p[1] ? &c : NULL)) { WARN("root %lu\n", i); continue; }
            if (c) {
                /* signing programs, time stamps */
                static const BYTE code[] = { 0x30, 20, 6, 8, 0x2B, 6, 1, 5, 5, 7, 3, 3, 6, 8, 0x2B, 6, 1, 5, 5, 7, 3, 8 };
                ULONGLONG t = ((ULONGLONG)(p[1] & 0x7FFFFFFF) + 11644473600ULL) * 10000000ULL; FILETIME ft; CRYPT_DATA_BLOB b;
                ft.dwLowDateTime = (DWORD)t; ft.dwHighDateTime = (DWORD)(t >> 32); b.cbData = sizeof ft; b.pbData = (BYTE *)&ft;
                if (p[1] & 0x7FFFFFFF) CertSetCertificateContextProperty(c, CERT_NOT_BEFORE_FILETIME_PROP_ID, 0, &b);
                b.cbData = sizeof code; b.pbData = (BYTE *)code;
                if (p[1] & 0x80000000) CertSetCertificateContextProperty(c, CERT_ENHKEY_USAGE_PROP_ID, 0, &b);
                CertFreeCertificateContext(c);
            }
        }
        store = s;
    }
    InterlockedExchange(&lock, 0);
    return store;
}
/* is a certificate one for signing programs or time stamps? */
static BOOL for_code(PCCERT_CONTEXT c)
{
    CERT_EXTENSION *e = CertFindExtension(szOID_ENHANCED_KEY_USAGE, c->pCertInfo->cExtension, c->pCertInfo->rgExtension); DWORD i;
    static const BYTE o[] = { 6, 8, 0x2B, 6, 1, 5, 5, 7, 3 };
    if (!e) return FALSE;
    for (i = 0; i + sizeof o < e->Value.cbData; i++)
        if (!memcmp(e->Value.pbData + i, o, sizeof o) && (e->Value.pbData[i + sizeof o] == 3 || e->Value.pbData[i + sizeof o] == 8)) return TRUE;
    return FALSE;
}
/* does this root refuse the end certificate, for its use or its date of issue? */
BOOL rn_root_distrusts(PCCERT_CONTEXT root, PCCERT_CONTEXT leaf)
{
    FILETIME ft; DWORD n = 0;
    if (CertGetCertificateContextProperty(root, CERT_ENHKEY_USAGE_PROP_ID, NULL, &n) && !for_code(leaf)) return TRUE;
    n = sizeof ft;
    if (!CertGetCertificateContextProperty(root, CERT_NOT_BEFORE_FILETIME_PROP_ID, &ft, &n)) return FALSE;
    return CompareFileTime(&leaf->pCertInfo->NotBefore, &ft) > 0;
}
/* Wine copies the roots of the machine it runs on into the registry here */
void CRYPT_ImportSystemRootCertsToReg(void) { }

/* ---- PKCS #12 ------------------------------------------------------------------ */
#define MAXC 32
typedef struct { BYTE *key; ULONG keylen; int n; struct { BYTE *p; ULONG n; } c[MAXC]; mbedtls_pk_context pk; } PFX;

static int oid_is(const mbedtls_asn1_buf *o, const char *v, size_t n) { return o->len == n && !memcmp(o->p, v, n); }
#define OID(o, s) oid_is(&(o), s, sizeof(s) - 1)
static int seq(BYTE **p, const BYTE *e, BYTE **end) { size_t n; int r = mbedtls_asn1_get_tag(p, e, &n, MBEDTLS_ASN1_CONSTRUCTED | MBEDTLS_ASN1_SEQUENCE); *end = *p + n; return r; }
static int ctx0(BYTE **p, const BYTE *e, BYTE **end) { size_t n; int r = mbedtls_asn1_get_tag(p, e, &n, MBEDTLS_ASN1_CONSTRUCTED | MBEDTLS_ASN1_CONTEXT_SPECIFIC); *end = *p + n; return r; }
static int getoid(BYTE **p, const BYTE *e, mbedtls_asn1_buf *o) { int r = mbedtls_asn1_get_tag(p, e, &o->len, MBEDTLS_ASN1_OID); o->p = *p; if (!r) *p += o->len; return r; }

/* pbeWithSHAAnd40BitRC2-CBC / 128: what most .pfx files keep their certificates under */
int rn_rc2_cbc_decrypt(const BYTE *key, int keylen, int bits, const BYTE *iv, const BYTE *in, size_t n, BYTE *out);
static int decrypt(const mbedtls_asn1_buf *alg, mbedtls_asn1_buf *par, const char *pwd, const WCHAR *wpwd, const BYTE *in, size_t n, BYTE *out, size_t *on)
{
    size_t pl = strlen(pwd);
    if (OID(*alg, "\x2A\x86\x48\x86\xF7\x0D\x01\x05\x0D")) return mbedtls_pkcs5_pbes2_ext(par, MBEDTLS_PKCS5_DECRYPT, (const BYTE *)pwd, pl, in, n, out, n, on);
    if (alg->len == 10 && !memcmp(alg->p, "\x2A\x86\x48\x86\xF7\x0D\x01\x0C\x01", 9)) {
        int kind = alg->p[9], r, it; BYTE key[16], iv[8], bmp[256], *p = par->p, *e = par->p + par->len, *s, *q; size_t sl, k, bl;
        if (kind == 3 || kind == 4)
            return mbedtls_pkcs12_pbe_ext(par, MBEDTLS_PKCS12_PBE_DECRYPT, kind == 3 ? MBEDTLS_CIPHER_DES_EDE3_CBC : MBEDTLS_CIPHER_DES_EDE_CBC, MBEDTLS_MD_SHA1, (const BYTE *)pwd, pl, in, n, out, n, on);
        if (kind != 5 && kind != 6) return MBEDTLS_ERR_PK_FEATURE_UNAVAILABLE;
        (void)q;
        if ((r = mbedtls_asn1_get_tag(&p, e, &sl, MBEDTLS_ASN1_OCTET_STRING))) return r;
        s = p; p += sl;
        if ((r = mbedtls_asn1_get_int(&p, e, &it))) return r;
        for (k = 0; wpwd[k] && k < 127; k++) { bmp[2 * k] = wpwd[k] >> 8; bmp[2 * k + 1] = (BYTE)wpwd[k]; }
        bmp[2 * k] = bmp[2 * k + 1] = 0; bl = 2 * k + 2;
        r = mbedtls_pkcs12_derivation(key, kind == 5 ? 16 : 5, bmp, bl, s, sl, MBEDTLS_MD_SHA1, MBEDTLS_PKCS12_DERIVE_KEY, it);
        if (!r) r = mbedtls_pkcs12_derivation(iv, 8, bmp, bl, s, sl, MBEDTLS_MD_SHA1, MBEDTLS_PKCS12_DERIVE_IV, it);
        if (!r) r = rn_rc2_cbc_decrypt(key, kind == 5 ? 16 : 5, kind == 5 ? 128 : 40, iv, in, n, out) ? 0 : MBEDTLS_ERR_PKCS12_PASSWORD_MISMATCH;
        if (r) return r;
        if (!n || !out[n - 1] || out[n - 1] > 8) return MBEDTLS_ERR_PKCS12_PASSWORD_MISMATCH;
        *on = n - out[n - 1];
        return 0;
    }
    return MBEDTLS_ERR_PK_FEATURE_UNAVAILABLE;
}
static int safe_contents(PFX *x, BYTE *p, BYTE *e, const char *pwd)
{
    BYTE *se, *be, *ve; mbedtls_asn1_buf id; int r; size_t n;
    if ((r = seq(&p, e, &se))) return r;
    while (p < se) {
        if ((r = seq(&p, se, &be)) || (r = getoid(&p, be, &id)) || (r = ctx0(&p, be, &ve))) return r;
        if (OID(id, "\x2A\x86\x48\x86\xF7\x0D\x01\x0C\x0A\x01\x03")) {            /* certBag */
            BYTE *ce, *oe; mbedtls_asn1_buf t;
            if ((r = seq(&p, ve, &ce)) || (r = getoid(&p, ce, &t)) || (r = ctx0(&p, ce, &oe)) || (r = mbedtls_asn1_get_tag(&p, oe, &n, MBEDTLS_ASN1_OCTET_STRING))) return r;
            if (x->n < MAXC && (x->c[x->n].p = malloc(n))) { memcpy(x->c[x->n].p, p, n); x->c[x->n++].n = (ULONG)n; }
        } else if ((OID(id, "\x2A\x86\x48\x86\xF7\x0D\x01\x0C\x0A\x01\x02") || OID(id, "\x2A\x86\x48\x86\xF7\x0D\x01\x0C\x0A\x01\x01")) && mbedtls_pk_get_type(&x->pk) == MBEDTLS_PK_NONE) {
            if ((r = mbedtls_pk_parse_key(&x->pk, p, ve - p, (const BYTE *)pwd, strlen(pwd), rn_rng, NULL))) return r;
        }
        p = be;
    }
    return 0;
}
static BYTE *rsa_blob(mbedtls_pk_context *pk, ULONG *len)
{   /* PRIVATEKEYBLOB for CryptImportKey */
    mbedtls_mpi N, P, Q, D, E, DP, DQ, QP; mbedtls_rsa_context *k; BYTE *b = NULL, *o; ULONG n, f; int r;
    if (mbedtls_pk_get_type(pk) != MBEDTLS_PK_RSA) return NULL;
    k = mbedtls_pk_rsa(*pk);
    mbedtls_mpi_init(&N); mbedtls_mpi_init(&P); mbedtls_mpi_init(&Q); mbedtls_mpi_init(&D); mbedtls_mpi_init(&E); mbedtls_mpi_init(&DP); mbedtls_mpi_init(&DQ); mbedtls_mpi_init(&QP);
    r = mbedtls_rsa_export(k, &N, &P, &Q, &D, &E); if (!r) r = mbedtls_rsa_export_crt(k, &DP, &DQ, &QP);
    n = (ULONG)mbedtls_mpi_size(&N); f = (n + 1) / 2; *len = sizeof(BLOBHEADER) + sizeof(RSAPUBKEY) + 2 * n + 5 * f;
    if (!r && (b = calloc(1, *len))) {
        BLOBHEADER *h = (BLOBHEADER *)b; RSAPUBKEY *u = (RSAPUBKEY *)(h + 1); BYTE e[4];
        h->bType = PRIVATEKEYBLOB; h->bVersion = CUR_BLOB_VERSION; h->aiKeyAlg = CALG_RSA_KEYX;
        u->magic = 0x32415352; u->bitlen = n * 8; mbedtls_mpi_write_binary_le(&E, e, 4); memcpy(&u->pubexp, e, 4);
        o = (BYTE *)(u + 1);
#define W(m, l) if (!r) { r = mbedtls_mpi_write_binary_le(&m, o, l); o += l; }
        W(N, n) W(P, f) W(Q, f) W(DP, f) W(DQ, f) W(QP, f) W(D, n)
#undef W
        if (r) { free(b); b = NULL; }
    }
    mbedtls_mpi_free(&N); mbedtls_mpi_free(&P); mbedtls_mpi_free(&Q); mbedtls_mpi_free(&D); mbedtls_mpi_free(&E); mbedtls_mpi_free(&DP); mbedtls_mpi_free(&DQ); mbedtls_mpi_free(&QP);
    return b;
}
static void pfx_free(PFX *x)
{
    int i;
    for (i = 0; i < x->n; i++) free(x->c[i].p);
    if (x->key) { memset(x->key, 0, x->keylen); free(x->key); }
    mbedtls_pk_free(&x->pk); free(x);
}
static NTSTATUS open_cert_store(void *args)
{
    const struct open_cert_store_params *a = args; PFX *x; BYTE *p = a->pfx->pbData, *e = p + a->pfx->cbData, *pe, *ce, *oe, *as, *q, *te; size_t n, asn; int r, v, i;
    char pwd[128 * 3 + 1]; const WCHAR *w = a->password ? a->password : L""; mbedtls_asn1_buf id;
    if (!rn_mbedtls_init() || !(x = calloc(1, sizeof *x))) return STATUS_NO_MEMORY;
    mbedtls_pk_init(&x->pk);
    if (!WideCharToMultiByte(CP_ACP, 0, w, -1, pwd, sizeof pwd, NULL, NULL)) pwd[0] = 0;
    if ((r = seq(&p, e, &pe)) || (r = mbedtls_asn1_get_int(&p, pe, &v)) || (r = seq(&p, pe, &ce)) || (r = getoid(&p, ce, &id)) || !OID(id, "\x2A\x86\x48\x86\xF7\x0D\x01\x07\x01") ||
        (r = ctx0(&p, ce, &oe)) || (r = mbedtls_asn1_get_tag(&p, oe, &asn, MBEDTLS_ASN1_OCTET_STRING))) goto bad;
    as = p; p = ce;
    if (p < pe) {                                      /* MacData: is the password right? */
        BYTE *me, *de, *ae, mk[64], mac[64], bmp[256], *dig, *salt; size_t dl, sl, k, bl; int it = 1; mbedtls_asn1_buf h; mbedtls_md_type_t md; const mbedtls_md_info_t *mi;
        if ((r = seq(&p, pe, &me)) || (r = seq(&p, me, &de)) || (r = seq(&p, de, &ae)) || (r = getoid(&p, ae, &h))) goto bad;
        p = ae;
        if ((r = mbedtls_asn1_get_tag(&p, de, &dl, MBEDTLS_ASN1_OCTET_STRING))) goto bad;
        dig = p; p = de;
        if ((r = mbedtls_asn1_get_tag(&p, me, &sl, MBEDTLS_ASN1_OCTET_STRING))) goto bad;
        salt = p; p += sl;
        if (p < me && (r = mbedtls_asn1_get_int(&p, me, &it))) goto bad;
        if ((r = mbedtls_oid_get_md_alg(&h, &md)) || !(mi = mbedtls_md_info_from_type(md)) || mbedtls_md_get_size(mi) != dl) goto bad;
        for (k = 0; w[k] && k < 127; k++) { bmp[2 * k] = w[k] >> 8; bmp[2 * k + 1] = (BYTE)w[k]; }
        bmp[2 * k] = bmp[2 * k + 1] = 0; bl = 2 * k + 2;
        if ((r = mbedtls_pkcs12_derivation(mk, dl, bmp, bl, salt, sl, md, MBEDTLS_PKCS12_DERIVE_MAC_KEY, it)) || (r = mbedtls_md_hmac(mi, mk, dl, as, asn, mac))) goto bad;
        if (memcmp(mac, dig, dl)) { pfx_free(x); SetLastError(ERROR_INVALID_PASSWORD); return STATUS_WRONG_PASSWORD; }
    }
    q = as; te = as + asn;
    if ((r = seq(&q, te, &te))) goto bad;
    while (q < te) {
        BYTE *ie, *xe;
        if ((r = seq(&q, te, &ie)) || (r = getoid(&q, ie, &id)) || (r = ctx0(&q, ie, &xe))) goto bad;
        if (OID(id, "\x2A\x86\x48\x86\xF7\x0D\x01\x07\x01")) {
            if ((r = mbedtls_asn1_get_tag(&q, xe, &n, MBEDTLS_ASN1_OCTET_STRING)) || (r = safe_contents(x, q, q + n, pwd))) goto bad;
        } else if (OID(id, "\x2A\x86\x48\x86\xF7\x0D\x01\x07\x06")) {
            BYTE *ee, *ci, *out; mbedtls_asn1_buf t, alg, par; size_t on = 0;
            if ((r = seq(&q, xe, &ee)) || (r = mbedtls_asn1_get_int(&q, ee, &v)) || (r = seq(&q, ee, &ci)) || (r = getoid(&q, ci, &t)) || (r = mbedtls_asn1_get_alg(&q, ci, &alg, &par)) ||
                (r = mbedtls_asn1_get_tag(&q, ci, &n, MBEDTLS_ASN1_CONTEXT_SPECIFIC))) goto bad;
            if (!(out = malloc(n + 16))) goto bad;
            r = decrypt(&alg, &par, pwd, w, q, n, out, &on);
            if (!r) r = safe_contents(x, out, out + on, pwd);
            free(out);
            if (r) goto bad;
        }
        q = ie;
    }
    if (!(x->key = rsa_blob(&x->pk, &x->keylen))) { WARN("no RSA key in the file\n"); r = -1; goto bad; }
    for (i = 0; i < x->n; i++) {                       /* the key's own certificate first */
        mbedtls_x509_crt c; int mine;
        mbedtls_x509_crt_init(&c);
        mine = !mbedtls_x509_crt_parse_der(&c, x->c[i].p, x->c[i].n) && !mbedtls_pk_check_pair(&c.pk, &x->pk, rn_rng, NULL);
        mbedtls_x509_crt_free(&c);
        if (mine) { BYTE *t = x->c[0].p; ULONG tn = x->c[0].n; x->c[0] = x->c[i]; x->c[i].p = t; x->c[i].n = tn; break; }
    }
    *a->data_ret = (ULONG_PTR)x;
    return STATUS_SUCCESS;
bad:
    WARN("PKCS #12: -0x%04x\n", r < 0 ? -r : r);
    pfx_free(x);
    SetLastError(r == MBEDTLS_ERR_PKCS12_PASSWORD_MISMATCH || r == MBEDTLS_ERR_PKCS5_PASSWORD_MISMATCH || r == MBEDTLS_ERR_PK_PASSWORD_MISMATCH ? ERROR_INVALID_PASSWORD : CRYPT_E_BAD_ENCODE);
    return STATUS_INVALID_PARAMETER;
}
static NTSTATUS hand(void *buf, DWORD *size, const BYTE *p, ULONG n)
{
    if (!buf || *size < n) { *size = n; return STATUS_BUFFER_TOO_SMALL; }
    memcpy(buf, p, n); *size = n;
    return STATUS_SUCCESS;
}
static NTSTATUS import_store_key(void *args) { const struct import_store_key_params *p = args; PFX *x = (PFX *)(ULONG_PTR)p->data; return hand(p->buf, p->buf_size, x->key, x->keylen); }
static NTSTATUS import_store_cert(void *args)
{
    const struct import_store_cert_params *p = args; PFX *x = (PFX *)(ULONG_PTR)p->data;
    return p->index >= (unsigned)x->n ? STATUS_NO_MORE_ENTRIES : hand(p->buf, p->buf_size, x->c[p->index].p, x->c[p->index].n);
}
static NTSTATUS close_cert_store(void *args) { const struct close_cert_store_params *p = args; if (p->data) pfx_free((PFX *)(ULONG_PTR)p->data); return STATUS_SUCCESS; }
static NTSTATUS enum_root_certs(void *args) { return STATUS_NO_MORE_ENTRIES; }
static NTSTATUS process_attach(void *args) { return STATUS_SUCCESS; }
static NTSTATUS process_detach(void *args) { return STATUS_SUCCESS; }
const unixlib_entry_t rn_crypt32_funcs[] = {           /* in the order of enum unix_funcs */
    process_attach, process_detach, open_cert_store, import_store_key, import_store_cert, close_cert_store, enum_root_certs
};
C_ASSERT(sizeof rn_crypt32_funcs / sizeof rn_crypt32_funcs[0] == unix_funcs_count);

/* ---- SChannel's own check of a server's certificate ---------------------------------
 *
 * SChannel clients that do not say SCH_CRED_MANUAL_CRED_VALIDATION rely on
 * it: the handshake must not succeed with a certificate that does not lead to
 * a trusted root, is out of date, or is another server's.  (Wine's schannel
 * leaves the check out; curl, .NET-less updaters and many others do not check
 * a second time.)
 */
SECURITY_STATUS rn_schan_validate(PCCERT_CONTEXT cert, const WCHAR *target, DWORD flags)
{
    CERT_CHAIN_PARA para; CERT_CHAIN_POLICY_PARA pp; CERT_CHAIN_POLICY_STATUS ps; SSL_EXTRA_CERT_CHAIN_POLICY_PARA ssl; PCCERT_CHAIN_CONTEXT chain;
    char usage[] = szOID_PKIX_KP_SERVER_AUTH; char *us[1]; DWORD cf = 0;
    memset(&para, 0, sizeof para); para.cbSize = sizeof para;
    us[0] = usage;
    para.RequestedUsage.dwType = USAGE_MATCH_TYPE_OR; para.RequestedUsage.Usage.cUsageIdentifier = 1; para.RequestedUsage.Usage.rgpszUsageIdentifier = us;
    if (flags & SCH_CRED_REVOCATION_CHECK_CHAIN_END_CERT) cf |= CERT_CHAIN_REVOCATION_CHECK_END_CERT;
    if (flags & SCH_CRED_REVOCATION_CHECK_CHAIN) cf |= CERT_CHAIN_REVOCATION_CHECK_CHAIN;
    if (flags & SCH_CRED_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT) cf |= CERT_CHAIN_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT;
    if (!CertGetCertificateChain(NULL, cert, NULL, cert->hCertStore, &para, cf, NULL, &chain)) { WARN("no chain: %08lx\n", GetLastError()); return SEC_E_CERT_UNKNOWN; }
    memset(&ssl, 0, sizeof ssl); ssl.cbSize = sizeof ssl; ssl.dwAuthType = AUTHTYPE_SERVER;
    ssl.pwszServerName = (flags & SCH_CRED_NO_SERVERNAME_CHECK) ? NULL : (WCHAR *)target;
    memset(&pp, 0, sizeof pp); pp.cbSize = sizeof pp; pp.pvExtraPolicyPara = &ssl;
    if (flags & SCH_CRED_IGNORE_NO_REVOCATION_CHECK) pp.dwFlags |= 0xF00;      /* ..._IGNORE_ALL_REV_UNKNOWN_FLAGS */
    if (flags & SCH_CRED_IGNORE_REVOCATION_OFFLINE) pp.dwFlags |= 0xF00;      /* ..._IGNORE_ALL_REV_UNKNOWN_FLAGS */
    memset(&ps, 0, sizeof ps); ps.cbSize = sizeof ps;
    if (!CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, chain, &pp, &ps)) ps.dwError = (DWORD)CERT_E_CRITICAL;
    CertFreeCertificateChain(chain);
    if (!ps.dwError) return SEC_E_OK;
    WARN("server certificate refused: %08lx\n", ps.dwError);
    switch (ps.dwError) {
    case CERT_E_UNTRUSTEDROOT: case CERT_E_CHAINING: case CERT_E_UNTRUSTEDCA: case CERT_E_UNTRUSTEDTESTROOT: return SEC_E_UNTRUSTED_ROOT;
    case CERT_E_EXPIRED: case CERT_E_VALIDITYPERIODNESTING: return SEC_E_CERT_EXPIRED;
    case CERT_E_CN_NO_MATCH: return SEC_E_WRONG_PRINCIPAL;
    case CERT_E_WRONG_USAGE: return SEC_E_CERT_WRONG_USAGE;
    case CRYPT_E_REVOKED: case CERT_E_REVOKED: return CRYPT_E_REVOKED;
    case CRYPT_E_NO_REVOCATION_CHECK: case CRYPT_E_REVOCATION_OFFLINE: return (SECURITY_STATUS)ps.dwError;
    default: return SEC_E_CERT_UNKNOWN;
    }
}
