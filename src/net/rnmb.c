/*
 * rnmb.c - REXNET.DLL: mbed TLS's needs, and small bridges to CryptoAPI
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Random numbers come from RtlGenRandom (ADVAPI32 of Windows 2000 and later;
 * REXSHIM's generator before that), time from the system clock, mutexes are
 * critical sections.
 */
#include "rn_pre.h"
#include <stdlib.h>
#include <string.h>
#include <windef.h>
#include <winbase.h>
#include <wincrypt.h>
#include <ntsecapi.h>
#include "rnmb.h"
#include "threading_alt.h"
#include "mbedtls/threading.h"
#include "mbedtls/entropy.h"
#include "mbedtls/platform_time.h"
#include "psa/crypto.h"

BOOLEAN WINAPI SystemFunction036(PVOID, ULONG);

/* ---- what the configuration (rnmbed.h) leaves to us ----------------------- */
int rn_rng(void *ctx, unsigned char *out, size_t n)
{
    return SystemFunction036(out, (ULONG)n) ? 0 : MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
}
int mbedtls_hardware_poll(void *data, unsigned char *out, size_t len, size_t *olen)
{
    if (!SystemFunction036(out, (ULONG)len)) return MBEDTLS_ERR_ENTROPY_SOURCE_FAILED;
    *olen = len;
    return 0;
}
mbedtls_ms_time_t mbedtls_ms_time(void)
{
    SYSTEMTIME st; FILETIME ft;
    GetSystemTime(&st); SystemTimeToFileTime(&st, &ft);
    return (mbedtls_ms_time_t)((((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime) / 10000 - 11644473600000ULL);
}
struct tm *mbedtls_platform_gmtime_r(const mbedtls_time_t *t, struct tm *tm)
{
    ULONGLONG v = ((ULONGLONG)(unsigned long)*t + 11644473600ULL) * 10000000ULL; FILETIME ft; SYSTEMTIME st;
    ft.dwLowDateTime = (DWORD)v; ft.dwHighDateTime = (DWORD)(v >> 32);
    if (!FileTimeToSystemTime(&ft, &st)) return NULL;
    memset(tm, 0, sizeof *tm);
    tm->tm_year = st.wYear - 1900; tm->tm_mon = st.wMonth - 1; tm->tm_mday = st.wDay; tm->tm_wday = st.wDayOfWeek;
    tm->tm_hour = st.wHour; tm->tm_min = st.wMinute; tm->tm_sec = st.wSecond;
    return tm;
}
static void m_init(mbedtls_threading_mutex_t *m) { InitializeCriticalSection(&m->cs); m->ok = 1; }
static void m_free(mbedtls_threading_mutex_t *m) { if (m->ok) { m->ok = 0; DeleteCriticalSection(&m->cs); } }
static int m_lock(mbedtls_threading_mutex_t *m) { if (!m->ok) return MBEDTLS_ERR_THREADING_BAD_INPUT_DATA; EnterCriticalSection(&m->cs); return 0; }
static int m_unlock(mbedtls_threading_mutex_t *m) { if (!m->ok) return MBEDTLS_ERR_THREADING_BAD_INPUT_DATA; LeaveCriticalSection(&m->cs); return 0; }

int rn_mbedtls_init(void)
{
    static LONG state;                                 /* 0 not yet, 1 being done, 2 ready, 3 failed */
    LONG s = InterlockedExchange(&state, state ? state : 1);
    if (s == 0) {
        mbedtls_threading_set_alt(m_init, m_free, m_lock, m_unlock);
        InterlockedExchange(&state, psa_crypto_init() == PSA_SUCCESS ? 2 : 3);
    } else while (state == 1) Sleep(1);
    return state == 2;
}

/* ---- keys -------------------------------------------------------------------- */
static int rd(mbedtls_mpi *m, const BYTE *p, size_t n) { return mbedtls_mpi_read_binary_le(m, p, n); }
/* BLOBHEADER, RSAPUBKEY ("RSA2"), then n, p, q, dp, dq, qinv, d - all little-endian */
int rn_pk_from_blob(mbedtls_pk_context *pk, const BYTE *b, size_t n)
{
    const RSAPUBKEY *h = (const RSAPUBKEY *)(b + sizeof(BLOBHEADER)); const BYTE *d = (const BYTE *)(h + 1);
    mbedtls_mpi N, P, Q, D, E; mbedtls_rsa_context *rsa; size_t k, f; int r; BYTE e[4];
    if (!b || n < sizeof(BLOBHEADER) + sizeof(RSAPUBKEY) || h->magic != 0x32415352) return MBEDTLS_ERR_PK_KEY_INVALID_FORMAT;
    k = (h->bitlen + 7) / 8; f = (h->bitlen + 15) / 16;
    if (n < sizeof(BLOBHEADER) + sizeof(RSAPUBKEY) + 2 * k + 5 * f) return MBEDTLS_ERR_PK_KEY_INVALID_FORMAT;
    if ((r = mbedtls_pk_setup(pk, mbedtls_pk_info_from_type(MBEDTLS_PK_RSA)))) return r;
    rsa = mbedtls_pk_rsa(*pk);
    mbedtls_mpi_init(&N); mbedtls_mpi_init(&P); mbedtls_mpi_init(&Q); mbedtls_mpi_init(&D); mbedtls_mpi_init(&E);
    memcpy(e, &h->pubexp, 4);
    if (!(r = rd(&N, d, k)) && !(r = rd(&P, d + k, f)) && !(r = rd(&Q, d + k + f, f)) &&
        !(r = rd(&D, d + k + 5 * f, k)) && !(r = rd(&E, e, 4)) &&
        !(r = mbedtls_rsa_import(rsa, &N, &P, &Q, &D, &E))) r = mbedtls_rsa_complete(rsa);
    mbedtls_mpi_free(&N); mbedtls_mpi_free(&P); mbedtls_mpi_free(&Q); mbedtls_mpi_free(&D); mbedtls_mpi_free(&E);
    return r;
}

void rn_add_issuers(mbedtls_x509_crt *chain, const BYTE *der, size_t n)
{
    PCCERT_CONTEXT c = CertCreateCertificateContext(X509_ASN_ENCODING, der, (DWORD)n); PCCERT_CHAIN_CONTEXT ch;
    CERT_CHAIN_PARA para; DWORD i;
    if (!c) return;
    memset(&para, 0, sizeof para); para.cbSize = sizeof para;
    if (CertGetCertificateChain(NULL, c, NULL, NULL, &para, 0, NULL, &ch)) {
        const CERT_SIMPLE_CHAIN *s = ch->cChain ? ch->rgpChain[0] : NULL;
        for (i = 1; s && i < s->cElement; i++) {
            PCCERT_CONTEXT e = s->rgpElement[i]->pCertContext;
            if (i + 1 == s->cElement && (s->rgpElement[i]->TrustStatus.dwInfoStatus & CERT_TRUST_IS_SELF_SIGNED)) break;
            mbedtls_x509_crt_parse_der(chain, e->pbCertEncoded, e->cbCertEncoded);
        }
        CertFreeCertificateChain(ch);
    }
    CertFreeCertificateContext(c);
}
