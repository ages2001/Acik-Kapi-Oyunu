/*
 * rexmem.h - RetroExtender: memcmp four bytes at a time
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Open Watcom's library compares with "repe cmpsb", four clock cycles for each
 * byte on a Pentium.  REXSHIM compares whole pictures: the memory of a DIB
 * section with what GDI saw last, at every drawing call (shimapi17.c; measured
 * on NT 3.1 during the setup of Office 2007: more than a third of REXSHIM's
 * time went into that one instruction).
 *
 * Included by one source file of a module; its definition is the one the
 * linker takes for the whole module.  Up to 31 bytes go one by one as before:
 * a search through memory may ask for more bytes than are left and count on
 * the first difference.
 */
#ifndef REXMEM_H
#define REXMEM_H
#ifdef __WATCOMC__
#include <string.h>
#pragma function(memcmp)
int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b;
    if (n >= 32) {
        const unsigned long *p = (const unsigned long *)a, *q = (const unsigned long *)b;
        for (; n >= 16; p += 4, q += 4, n -= 16)
            if ((p[0] ^ q[0]) | (p[1] ^ q[1]) | (p[2] ^ q[2]) | (p[3] ^ q[3])) break;
        x = (const unsigned char *)p; y = (const unsigned char *)q;
    }
    for (; n; n--, x++, y++) if (*x != *y) return *x < *y ? -1 : 1;
    return 0;
}
#endif
#endif
