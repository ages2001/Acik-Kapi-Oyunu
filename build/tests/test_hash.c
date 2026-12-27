/* test_hash.c - host-side check of src/shim/rexhash.h against known vectors
 * by the Retro Driver Consortium (initial development: ages2001);  cc -I src/shim build/tests/test_hash.c && ./a.out */
#include <stdio.h>
#include "rexhash.h"
static int t(int alg, const char *msg, unsigned long rep, const char *hex)
{
    RXH_CTX c; unsigned char d[64]; char h[129]; unsigned i, n = rxh_size(alg); unsigned long r;
    rxh_init(&c, alg);
    for (r = 0; r < rep; r++) rxh_update(&c, (const unsigned char *)msg, strlen(msg));
    rxh_final(&c, d);
    for (i = 0; i < n; i++) sprintf(h + 2 * i, "%02x", d[i]);
    if (strcmp(h, hex)) { printf("FAIL alg %d '%s': %s\n", alg, msg, h); return 1; }
    return 0;
}
int main(void)
{
    int f = 0;
    f += t(RXH_MD5, "", 1, "d41d8cd98f00b204e9800998ecf8427e");
    f += t(RXH_MD5, "abc", 1, "900150983cd24fb0d6963f7d28e17f72");
    f += t(RXH_MD5, "12345678901234567890123456789012345678901234567890123456789012345678901234567890", 1, "57edf4a22be3c955ac49da2e2107b67a");
    f += t(RXH_SHA1, "abc", 1, "a9993e364706816aba3e25717850c26c9cd0d89d");
    f += t(RXH_SHA1, "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 1, "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
    f += t(RXH_SHA1, "a", 1000000, "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
    f += t(RXH_SHA256, "", 1, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    f += t(RXH_SHA256, "abc", 1, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    f += t(RXH_SHA256, "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 1, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    f += t(RXH_SHA384, "abc", 1, "cb00753f45a35e8bb5a03d699ac65007272c32ab0eded1631a8b605a43ff5bed8086072ba1e7cc2358baeca134c825a7");
    f += t(RXH_SHA512, "abc", 1, "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f");
    f += t(RXH_SHA512, "abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmnoijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu", 1, "8e959b75dae313da8cf4f72814fc143f8f7779c6eb9f7fa17299aeadb6889018501d289e4900f7e4331b99dec4b5433ac7d329eeb6dd26545e96e55b874be909");
    f += t(RXH_SHA512, "a", 1000000, "e718483d0ce769644e2e42c7bc15b4638e1f98b13b2044285632a803afa973ebde0ff244877ea60a4cb0432ce577c31beb009c5c2c49aa2e4eadb217ad8cc09b");
    printf(f ? "%d FAILED\n" : "all hash vectors OK\n", f);
    return f != 0;
}
