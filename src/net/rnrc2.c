/*
 * rnrc2.c - REXNET.DLL: RC2-CBC for old PKCS #12 files, on LibTomCrypt
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#include <stdlib.h>
#include <string.h>
#include "tomcrypt.h"
int rn_rc2_cbc_decrypt(const unsigned char *key, int keylen, int bits, const unsigned char *iv, const unsigned char *in, size_t n, unsigned char *out)
{
    symmetric_key k; unsigned char v[8], c[8]; size_t i; int j;
    if ((n & 7) || rc2_setup_ex(key, keylen, bits, 0, &k) != CRYPT_OK) return 0;
    memcpy(v, iv, 8);
    for (i = 0; i < n; i += 8) {
        memcpy(c, in + i, 8);
        if (rc2_ecb_decrypt(c, out + i, &k) != CRYPT_OK) return 0;
        for (j = 0; j < 8; j++) out[i + j] ^= v[j];
        memcpy(v, c, 8);
    }
    return 1;
}
