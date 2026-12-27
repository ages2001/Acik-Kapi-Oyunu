/*
 * rnmb.h - REXNET.DLL: mbed TLS as the DLL's parts use it
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef RNMB_H
#define RNMB_H
#include "mbedtls/build_info.h"
#include "mbedtls/ssl.h"
#include "mbedtls/ssl_ciphersuites.h"
#include "mbedtls/x509_crt.h"
#include "mbedtls/pk.h"
#include "mbedtls/rsa.h"
#include "mbedtls/ecp.h"
#include "mbedtls/ecdsa.h"
#include "mbedtls/ecdh.h"
#include "mbedtls/dhm.h"
#include "mbedtls/bignum.h"
#include "mbedtls/error.h"
#include "mbedtls/debug.h"
int rn_mbedtls_init(void);                                       /* once per process; 1 = ready */
int rn_rng(void *ctx, unsigned char *out, size_t n);             /* the system's generator (RtlGenRandom) */
int rn_pk_from_blob(mbedtls_pk_context *pk, const BYTE *blob, size_t n);   /* a CryptoAPI PRIVATEKEYBLOB */
void rn_add_issuers(mbedtls_x509_crt *chain, const BYTE *der, size_t n);   /* the certificates between it and its root */
#endif
