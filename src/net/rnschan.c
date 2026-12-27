/*
 * rnschan.c - REXNET.DLL: SChannel's TLS, on mbed TLS
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * secur32's SSPI code (Wine's schannel.c) hands the protocol work to a table
 * of functions; in Wine they call GnuTLS, here mbed TLS 3: TLS 1.2 and 1.3,
 * client and server.  Everything TLS wants to send goes into a queue of the
 * session first and from there into the caller's output buffers, so a message
 * that comes up while the caller only reads (an alert, a key update) is not
 * lost: it goes out with the next call that has somewhere to put it.
 *
 * What the peer's certificate is worth is not decided here (authmode NONE):
 * SChannel's own check is rn_schan_validate, called by establish_context when
 * the handshake is done, unless the program said it checks by itself
 * (SCH_CRED_MANUAL_CRED_VALIDATION, ISC_REQ_MANUAL_CRED_VALIDATION).
 */
#include "ntstatus.h"
#define WIN32_NO_STATUS
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#define SECURITY_WIN32
#include <windef.h>
#include <winbase.h>
#include <winternl.h>
#include <wincrypt.h>
#include <sspi.h>
#include <schannel.h>
#include "secur32_priv.h"
#include "wine/debug.h"
#include "wine/unixlib.h"
#include "rnmb.h"

WINE_DEFAULT_DEBUG_CHANNEL(secur32);

typedef struct {
    int refs, have;                                    /* have: a certificate with its key */
    mbedtls_x509_crt crt;
    mbedtls_pk_context key;
} RN_CRED;

typedef struct {
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    RN_CRED *cred;
    const BYTE *in; size_t inlen, inpos;               /* what this call brought */
    BYTE *q; size_t qlen, qcap;                        /* waiting to be sent */
    char *alpn_mem; const char *alpn[17];
    int server, done;
} RN_SESS;

#define SESS(h) ((RN_SESS *)(ULONG_PTR)(h))

static int g_err;                                      /* the last mbed TLS error, for traces */
static NTSTATUS fail(const char *what, int err, NTSTATUS st)
{
    char t[128];
    mbedtls_strerror(err, t, sizeof t);
    g_err = err;
    WARN("%s: -0x%04x %s\n", what, (unsigned)-err, t);
    return st;
}

/* ---- the byte stream ------------------------------------------------------- */
static int push(void *ctx, const unsigned char *b, size_t n)
{
    RN_SESS *s = ctx;
    if (s->qlen + n > s->qcap) {
        size_t c = s->qcap ? s->qcap : 4096; BYTE *g;
        while (c < s->qlen + n) c *= 2;
        g = realloc(s->q, c);
        if (!g) return MBEDTLS_ERR_SSL_ALLOC_FAILED;
        s->q = g; s->qcap = c;
    }
    memcpy(s->q + s->qlen, b, n);
    s->qlen += n;
    return (int)n;
}
static int pull(void *ctx, unsigned char *b, size_t n)
{
    RN_SESS *s = ctx; size_t k = s->inlen - s->inpos;
    if (!k) return MBEDTLS_ERR_SSL_WANT_READ;
    if (n > k) n = k;
    memcpy(b, s->in + s->inpos, n);
    s->inpos += n;
    return (int)n;
}
static void take_input(RN_SESS *s, const SecBufferDesc *d, ULONG limit)
{   /* the callers pass one buffer and how much of it is complete records */
    s->in = NULL; s->inlen = s->inpos = 0;
    if (!d || !d->cBuffers) return;
    s->in = d->pBuffers[0].pvBuffer;
    s->inlen = d->pBuffers[0].cbBuffer;
    if (limit < s->inlen) s->inlen = limit;
}
/* the queue into the output buffers one after the other; the buffer reached and the offset in it */
static void give_output(RN_SESS *s, const SecBufferDesc *d, int *idx, ULONG *off)
{
    size_t pos = 0; ULONG i;
    *idx = -1; *off = 0;
    if (!d) return;
    for (i = 0; i < d->cBuffers && pos < s->qlen; i++) {
        size_t k = d->pBuffers[i].cbBuffer;
        if (!k || !d->pBuffers[i].pvBuffer) continue;
        if (k > s->qlen - pos) k = s->qlen - pos;
        memcpy(d->pBuffers[i].pvBuffer, s->q + pos, k);
        pos += k; *idx = (int)i; *off = (ULONG)k;
    }
    s->qlen -= pos;
    if (s->qlen) memmove(s->q, s->q + pos, s->qlen);
}

/* ---- set-up ------------------------------------------------------------------ */
static NTSTATUS process_attach(void *args) { return rn_mbedtls_init() ? STATUS_SUCCESS : STATUS_DLL_NOT_FOUND; }
static NTSTATUS process_detach(void *args) { return STATUS_SUCCESS; }
static NTSTATUS get_enabled_protocols(void *args)
{
    return SP_PROT_TLS1_2_CLIENT | SP_PROT_TLS1_3_CLIENT | SP_PROT_TLS1_2_SERVER | SP_PROT_TLS1_3_SERVER;
}

static void rel_cred(RN_CRED *c)
{
    if (!c || InterlockedDecrement((LONG *)&c->refs)) return;
    mbedtls_x509_crt_free(&c->crt); mbedtls_pk_free(&c->key);
    free(c);
}
static NTSTATUS allocate_certificate_credentials(void *args)
{
    const struct allocate_certificate_credentials_params *p = args; RN_CRED *c; int r;
    p->c->credentials = 0;
    if (!(c = calloc(1, sizeof *c))) return SEC_E_INSUFFICIENT_MEMORY;
    c->refs = 1;
    mbedtls_x509_crt_init(&c->crt); mbedtls_pk_init(&c->key);
    if (p->cert_blob) {
        /* the certificate, then the ones that lead to its root (rn_schan_chain appended them) */
        r = mbedtls_x509_crt_parse_der(&c->crt, p->cert_blob, p->cert_size);
        if (!r) r = rn_pk_from_blob(&c->key, p->key_blob, p->key_size);
        if (r) { rel_cred(c); return fail("credentials", r, SEC_E_UNKNOWN_CREDENTIALS); }
        rn_add_issuers(&c->crt, p->cert_blob, p->cert_size);
        c->have = 1;
    }
    p->c->credentials = (ULONG_PTR)c;
    return SEC_E_OK;
}
static NTSTATUS free_certificate_credentials(void *args)
{
    const struct free_certificate_credentials_params *p = args;
    rel_cred((RN_CRED *)(ULONG_PTR)p->c->credentials);
    p->c->credentials = 0;
    return SEC_E_OK;
}

static void free_sess(RN_SESS *s)
{
    if (!s) return;
    mbedtls_ssl_free(&s->ssl); mbedtls_ssl_config_free(&s->conf);
    rel_cred(s->cred);
    free(s->q); free(s->alpn_mem); free(s);
}
static void dbg(void *ctx, int level, const char *file, int line, const char *text)
{
    const char *b = strrchr(file, '/');
    rn_dbg_printf(0, "mbedtls", b ? b + 1 : file, "%d: %s", line, text);
}
/* What is offered: Windows' list of today.  ChaCha20-Poly1305 comes first - without a CPU's AES instructions it
 * is several times faster than AES-GCM, and that is every CPU these systems run on. */
static const int suites[] = {
    MBEDTLS_TLS1_3_CHACHA20_POLY1305_SHA256, MBEDTLS_TLS1_3_AES_128_GCM_SHA256, MBEDTLS_TLS1_3_AES_256_GCM_SHA384,
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256, MBEDTLS_TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256,
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256, MBEDTLS_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384, MBEDTLS_TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384,
    MBEDTLS_TLS_DHE_RSA_WITH_AES_128_GCM_SHA256, MBEDTLS_TLS_DHE_RSA_WITH_AES_256_GCM_SHA384,
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA256, MBEDTLS_TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA256,
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_256_CBC_SHA384, MBEDTLS_TLS_ECDHE_RSA_WITH_AES_256_CBC_SHA384,
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_128_CBC_SHA, MBEDTLS_TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA,
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_256_CBC_SHA, MBEDTLS_TLS_ECDHE_RSA_WITH_AES_256_CBC_SHA,
    MBEDTLS_TLS_RSA_WITH_AES_128_GCM_SHA256, MBEDTLS_TLS_RSA_WITH_AES_256_GCM_SHA384,
    MBEDTLS_TLS_RSA_WITH_AES_128_CBC_SHA256, MBEDTLS_TLS_RSA_WITH_AES_256_CBC_SHA256,
    MBEDTLS_TLS_RSA_WITH_AES_128_CBC_SHA, MBEDTLS_TLS_RSA_WITH_AES_256_CBC_SHA, 0
};
static NTSTATUS create_session(void *args)
{
    const struct create_session_params *p = args; RN_SESS *s; int r;
    DWORD prot = p->cred->enabled_protocols;
    *p->session = 0;
    if (!(s = calloc(1, sizeof *s))) return SEC_E_INSUFFICIENT_MEMORY;
    s->server = p->cred->credential_use == SECPKG_CRED_INBOUND;
    s->cred = (RN_CRED *)(ULONG_PTR)p->cred->credentials;
    InterlockedIncrement((LONG *)&s->cred->refs);
    mbedtls_ssl_init(&s->ssl); mbedtls_ssl_config_init(&s->conf);
    r = mbedtls_ssl_config_defaults(&s->conf, s->server ? MBEDTLS_SSL_IS_SERVER : MBEDTLS_SSL_IS_CLIENT,
                                    MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
    if (r) { free_sess(s); return fail("config", r, SEC_E_INTERNAL_ERROR); }
    mbedtls_ssl_conf_rng(&s->conf, rn_rng, NULL);
    mbedtls_ssl_conf_ciphersuites(&s->conf, suites);
    if (rn_dbg_level >= 2) { mbedtls_ssl_conf_dbg(&s->conf, dbg, NULL); mbedtls_debug_set_threshold(3); }
    mbedtls_ssl_conf_authmode(&s->conf, MBEDTLS_SSL_VERIFY_NONE);   /* see the head of this file */
    mbedtls_ssl_conf_renegotiation(&s->conf, MBEDTLS_SSL_RENEGOTIATION_DISABLED);
    if (s->server) prot = ((prot & SP_PROT_TLS1_2_SERVER) ? 1 : 0) | ((prot & SP_PROT_TLS1_3_SERVER) ? 2 : 0);
    else prot = ((prot & SP_PROT_TLS1_2_CLIENT) ? 1 : 0) | ((prot & SP_PROT_TLS1_3_CLIENT) ? 2 : 0);
    mbedtls_ssl_conf_min_tls_version(&s->conf, (prot & 1) ? MBEDTLS_SSL_VERSION_TLS1_2 : MBEDTLS_SSL_VERSION_TLS1_3);
    mbedtls_ssl_conf_max_tls_version(&s->conf, (prot & 2) ? MBEDTLS_SSL_VERSION_TLS1_3 : MBEDTLS_SSL_VERSION_TLS1_2);
    if (s->cred->have) {
        r = mbedtls_ssl_conf_own_cert(&s->conf, &s->cred->crt, &s->cred->key);
        if (r) { free_sess(s); return fail("own certificate", r, SEC_E_INTERNAL_ERROR); }
    }
    r = mbedtls_ssl_setup(&s->ssl, &s->conf);
    if (r) { free_sess(s); return fail("setup", r, SEC_E_INTERNAL_ERROR); }
    /* a client without a name must say so: mbed TLS refuses to leave it open by accident */
    if (!s->server) mbedtls_ssl_set_hostname(&s->ssl, NULL);
    mbedtls_ssl_set_bio(&s->ssl, s, push, pull, NULL);
    *p->session = (ULONG_PTR)s;
    return STATUS_SUCCESS;
}
static NTSTATUS dispose_session(void *args) { free_sess(SESS(((struct session_params *)args)->session)); return STATUS_SUCCESS; }

static NTSTATUS set_session_target(void *args)
{   /* server name indication: names only, not addresses (RFC 6066) */
    const struct set_session_target_params *p = args; const char *c; int name = 0;
    for (c = p->target; *c; c++) if (!((*c >= '0' && *c <= '9') || *c == '.')) name = 1;
    if (strchr(p->target, ':')) name = 0;
    if (name) mbedtls_ssl_set_hostname(&SESS(p->session)->ssl, p->target);
    return STATUS_SUCCESS;
}
/* SEC_APPLICATION_PROTOCOLS: ULONG size; { ULONG ext; USHORT len; (byte length, name) ... } */
static NTSTATUS set_application_protocols(void *args)
{
    const struct set_application_protocols_params *p = args; RN_SESS *s = SESS(p->session);
    const BYTE *b = p->buffer, *e; ULONG ext; unsigned len; int n = 0; char *o; int r;
    if (p->buflen < 10) return SEC_E_INVALID_PARAMETER;
    memcpy(&ext, b + 4, 4);
    if (ext != SecApplicationProtocolNegotiationExt_ALPN) return SEC_E_UNSUPPORTED_FUNCTION;
    len = b[8] | (b[9] << 8);
    if (len > p->buflen - 10) return SEC_E_INVALID_PARAMETER;
    free(s->alpn_mem);
    s->alpn_mem = o = malloc(len + 1);
    if (!o) return SEC_E_INSUFFICIENT_MEMORY;
    for (b += 10, e = b + len; b < e && n < 16; b += 1 + b[0]) {
        if (!b[0] || b + 1 + b[0] > e) break;
        memcpy(o, b + 1, b[0]); o[b[0]] = 0;
        s->alpn[n++] = o; o += b[0] + 1;
    }
    s->alpn[n] = NULL;
    r = n ? mbedtls_ssl_conf_alpn_protocols(&s->conf, s->alpn) : 0;
    return r ? fail("ALPN", r, SEC_E_INTERNAL_ERROR) : SEC_E_OK;
}
static NTSTATUS get_application_protocol(void *args)
{
    const struct get_application_protocol_params *p = args;
    const char *a = mbedtls_ssl_get_alpn_protocol(&SESS(p->session)->ssl);
    memset(p->protocol, 0, sizeof *p->protocol);
    p->protocol->ProtoNegoStatus = SecApplicationProtocolNegotiationStatus_None;
    if (a) {
        size_t n = strlen(a);
        p->protocol->ProtoNegoStatus = SecApplicationProtocolNegotiationStatus_Success;
        p->protocol->ProtoNegoExt = SecApplicationProtocolNegotiationExt_ALPN;
        p->protocol->ProtocolIdSize = (unsigned char)n;
        memcpy(p->protocol->ProtocolId, a, n);
    }
    return SEC_E_OK;
}
static NTSTATUS nothing(void *args) { return STATUS_SUCCESS; }      /* DTLS is not here */

/* ---- the handshake ----------------------------------------------------------- */
static NTSTATUS handshake(void *args)
{
    const struct handshake_params *p = args; RN_SESS *s = SESS(p->session); NTSTATUS st; int r;
    take_input(s, p->input, p->input_size);
    if (p->control_token) {
        r = p->alert_number == TLS1_ALERT_CLOSE_NOTIFY ? mbedtls_ssl_close_notify(&s->ssl) :
            mbedtls_ssl_send_alert_message(&s->ssl, p->alert_type == TLS1_ALERT_FATAL ? 2 : 1, (unsigned char)p->alert_number);
        st = r ? fail("alert", r, SEC_E_INTERNAL_ERROR) : SEC_E_OK;
    } else if (s->done) st = SEC_E_OK;
    else {
        r = mbedtls_ssl_handshake(&s->ssl);
        if (!r) { s->done = 1; st = SEC_E_OK; }
        else if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE) st = SEC_I_CONTINUE_NEEDED;
        else {
            st = SEC_E_ILLEGAL_MESSAGE;                /* 0x80090326, what SChannel gives for a fatal alert too */
            if (r == MBEDTLS_ERR_SSL_BAD_PROTOCOL_VERSION || r == MBEDTLS_ERR_SSL_HANDSHAKE_FAILURE) st = SEC_E_ALGORITHM_MISMATCH;
            else if (r == MBEDTLS_ERR_SSL_ALLOC_FAILED) st = SEC_E_INSUFFICIENT_MEMORY;
            else if (r == MBEDTLS_ERR_SSL_CONN_EOF) st = SEC_E_INCOMPLETE_MESSAGE;
            st = fail("handshake", r, st);
        }
    }
    *p->input_offset = (ULONG)s->inpos;
    give_output(s, p->output, p->output_buffer_idx, p->output_offset);
    s->in = NULL; s->inlen = s->inpos = 0;
    return st;
}

/* ---- data --------------------------------------------------------------------- */
static NTSTATUS do_send(void *args)
{
    const struct send_params *p = args; RN_SESS *s = SESS(p->session); ULONG n = 0; int r;
    s->in = NULL; s->inlen = s->inpos = 0;
    do {
        r = mbedtls_ssl_write(&s->ssl, (const BYTE *)p->buffer + n, p->length - n);
        if (r < 0) return fail("write", r, SEC_E_INTERNAL_ERROR);
        n += (ULONG)r;
    } while (n < p->length);
    give_output(s, p->output, p->output_buffer_idx, p->output_offset);
    if (s->qlen) { s->qlen = 0; WARN("output buffers too small\n"); return SEC_E_BUFFER_TOO_SMALL; }
    return SEC_E_OK;
}
static NTSTATUS do_recv(void *args)
{
    const struct recv_params *p = args; RN_SESS *s = SESS(p->session); ULONG got = 0; NTSTATUS st = SEC_E_OK; int r;
    take_input(s, p->input, p->input_size);
    while (got < *p->length) {
        r = mbedtls_ssl_read(&s->ssl, (BYTE *)p->buffer + got, *p->length - got);
        if (r > 0) { got += (ULONG)r; continue; }
        if (r == MBEDTLS_ERR_SSL_WANT_READ) break;
        if (r == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET || r == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
        if (r == 0 || r == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY || r == MBEDTLS_ERR_SSL_CONN_EOF) { if (!got) st = SEC_I_CONTEXT_EXPIRED; break; }
        st = fail("read", r, r == MBEDTLS_ERR_SSL_INVALID_MAC ? SEC_E_MESSAGE_ALTERED : SEC_E_DECRYPT_FAILURE);
        break;
    }
    *p->length = got;
    s->in = NULL; s->inlen = s->inpos = 0;
    return st;
}
/* how many bytes a record grows by: SECPKG_ATTR_STREAM_SIZES (schannel.c) */
int rn_schan_expansion(schan_session h) { int r = mbedtls_ssl_get_record_expansion(&SESS(h)->ssl); return r > 0 ? r : 5 + 256 + 64; }

/* ---- what was agreed on ----------------------------------------------------------- */
static const char *suite(RN_SESS *s) { const char *n = mbedtls_ssl_get_ciphersuite(&s->ssl); return n ? n : ""; }
static NTSTATUS get_session_cipher_block_size(void *args)
{
    const char *n = suite(SESS(((struct session_params *)args)->session));
    return strstr(n, "CHACHA20") ? 1 : 16;
}
static NTSTATUS get_max_message_size(void *args)
{
    int r = mbedtls_ssl_get_max_out_record_payload(&SESS(((struct session_params *)args)->session)->ssl);
    return r > 0 ? r : 16384;
}
static NTSTATUS get_connection_info(void *args)
{
    const struct get_connection_info_params *p = args; RN_SESS *s = SESS(p->session); const char *n = suite(s);
    SecPkgContext_ConnectionInfo *i = p->info; int t13 = mbedtls_ssl_get_version_number(&s->ssl) == MBEDTLS_SSL_VERSION_TLS1_3;
    memset(i, 0, sizeof *i);
    i->dwProtocol = s->server ? (t13 ? SP_PROT_TLS1_3_SERVER : SP_PROT_TLS1_2_SERVER) : (t13 ? SP_PROT_TLS1_3_CLIENT : SP_PROT_TLS1_2_CLIENT);
    if (strstr(n, "CHACHA20")) { i->aiCipher = 0; i->dwCipherStrength = 256; }     /* CryptoAPI has no number for it */
    else if (strstr(n, "AES-128")) { i->aiCipher = CALG_AES_128; i->dwCipherStrength = 128; }
    else if (strstr(n, "AES-256")) { i->aiCipher = CALG_AES_256; i->dwCipherStrength = 256; }
    if (strstr(n, "SHA384")) { i->aiHash = CALG_SHA_384; i->dwHashStrength = 384; }
    else if (strstr(n, "SHA256")) { i->aiHash = CALG_SHA_256; i->dwHashStrength = 256; }
    else { i->aiHash = CALG_SHA1; i->dwHashStrength = 160; }
    if (t13 || strstr(n, "ECDHE")) { i->aiExch = CALG_ECDH_EPHEM; i->dwExchStrength = 256; }
    else if (strstr(n, "DHE")) { i->aiExch = CALG_DH_EPHEM; i->dwExchStrength = 2048; }
    else {
        const mbedtls_x509_crt *c = mbedtls_ssl_get_peer_cert(&s->ssl);
        i->aiExch = CALG_RSA_KEYX; i->dwExchStrength = c ? (DWORD)mbedtls_pk_get_bitlen(&c->pk) : 2048;
    }
    return SEC_E_OK;
}
static void wcs(WCHAR *o, const char *a, int cap) { int k = 0; for (; a[k] && k < cap - 1; k++) o[k] = (BYTE)a[k]; o[k] = 0; }
static NTSTATUS get_cipher_info(void *args)
{
    const struct get_cipher_info_params *p = args; RN_SESS *s = SESS(p->session); const char *n = suite(s); char t[SZ_ALG_MAX_SIZE]; int k;
    SecPkgContext_CipherInfo *i = p->info; int t13 = mbedtls_ssl_get_version_number(&s->ssl) == MBEDTLS_SSL_VERSION_TLS1_3;
    memset(i, 0, sizeof *i);
    i->dwVersion = SECPKGCONTEXT_CIPHERINFO_V1;
    i->dwProtocol = t13 ? 0x304 : 0x303;
    i->dwCipherSuite = i->dwBaseCipherSuite = (DWORD)mbedtls_ssl_get_ciphersuite_id_from_ssl(&s->ssl);
    /* TLS-ECDHE-RSA-WITH-AES-128-GCM-SHA256 -> TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256; TLS1-3-AES... -> TLS_AES... */
    if (!strncmp(n, "TLS1-3-", 7)) { strcpy(t, "TLS_"); k = 4; n += 7; } else k = 0;
    for (; *n && k < SZ_ALG_MAX_SIZE - 1; n++) t[k++] = *n == '-' ? '_' : *n;
    t[k] = 0;
    wcs(i->szCipherSuite, t, SZ_ALG_MAX_SIZE);
    wcs(i->szCipher, strstr(t, "AES") ? "AES" : strstr(t, "CHACHA20") ? "CHACHA20_POLY1305" : "CAMELLIA", SZ_ALG_MAX_SIZE);
    i->dwCipherLen = strstr(t, "128") ? 128 : 256;
    i->dwCipherBlockLen = strstr(t, "CHACHA20") ? 1 : 16;
    wcs(i->szHash, strstr(t, "SHA384") ? "SHA384" : strstr(t, "SHA256") ? "SHA256" : "SHA1", SZ_ALG_MAX_SIZE);
    i->dwHashLen = strstr(t, "SHA384") ? 384 : strstr(t, "SHA256") ? 256 : 160;
    wcs(i->szExchange, t13 ? "" : strstr(t, "ECDHE") ? "ECDH" : strstr(t, "DHE") ? "DH" : "RSA", SZ_ALG_MAX_SIZE);
    wcs(i->szCertificate, t13 ? "" : strstr(t, "ECDSA") ? "ECDSA" : "RSA", SZ_ALG_MAX_SIZE);
    return SEC_E_OK;
}
static NTSTATUS get_key_signature_algorithm(void *args)
{
    const mbedtls_x509_crt *c = mbedtls_ssl_get_peer_cert(&SESS(((struct session_params *)args)->session)->ssl);
    return !c ? 0 : mbedtls_pk_can_do(&c->pk, MBEDTLS_PK_RSA) ? CALG_RSA_SIGN : CALG_ECDSA;
}
static NTSTATUS get_session_peer_certificate(void *args)
{
    const struct get_session_peer_certificate_params *p = args; const mbedtls_x509_crt *c, *first;
    ULONG n = 0, size, *sizes; BYTE *o;
    first = mbedtls_ssl_get_peer_cert(&SESS(p->session)->ssl);
    if (!first) return SEC_E_INTERNAL_ERROR;
    for (c = first, size = 0; c; c = c->next) { n++; size += (ULONG)c->raw.len + sizeof(ULONG); }
    if (!p->buffer || *p->bufsize < size) { *p->bufsize = size; return SEC_E_BUFFER_TOO_SMALL; }
    sizes = (ULONG *)p->buffer; o = p->buffer + n * sizeof(ULONG);
    for (c = first, n = 0; c; c = c->next) { sizes[n++] = (ULONG)c->raw.len; memcpy(o, c->raw.p, c->raw.len); o += c->raw.len; }
    *p->bufsize = size; *p->retcount = n;
    return SEC_E_OK;
}
static NTSTATUS get_unique_channel_binding(void *args)
{   /* tls-unique (RFC 5929): the client's Finished message; TLS 1.3 has none */
    const struct get_unique_channel_binding_params *p = args; RN_SESS *s = SESS(p->session); ULONG n; const char *v;
    if (mbedtls_ssl_get_version_number(&s->ssl) == MBEDTLS_SSL_VERSION_TLS1_3) return SEC_E_UNSUPPORTED_FUNCTION;
    n = (ULONG)s->ssl.MBEDTLS_PRIVATE(verify_data_len);
    v = s->server ? s->ssl.MBEDTLS_PRIVATE(peer_verify_data) : s->ssl.MBEDTLS_PRIVATE(own_verify_data);
    if (!n) return SEC_E_INTERNAL_ERROR;
    if (!p->buffer || *p->bufsize < n) { *p->bufsize = n; return SEC_E_BUFFER_TOO_SMALL; }
    memcpy(p->buffer, v, n); *p->bufsize = n;
    return SEC_E_OK;
}

const unixlib_entry_t rn_secur32_funcs[] = {           /* in the order of enum schan_funcs */
    process_attach, process_detach, allocate_certificate_credentials, create_session, dispose_session,
    free_certificate_credentials, get_application_protocol, get_cipher_info, get_connection_info,
    get_enabled_protocols, get_key_signature_algorithm, get_max_message_size, get_session_cipher_block_size,
    get_session_peer_certificate, get_unique_channel_binding, handshake, do_recv, do_send,
    set_application_protocols, nothing, set_session_target, nothing
};
C_ASSERT(sizeof rn_secur32_funcs / sizeof rn_secur32_funcs[0] == unix_funcs_count);
