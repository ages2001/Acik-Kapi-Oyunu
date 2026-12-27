/*
 * locdump.c - what GetLocaleInfoW says for the LCTYPEs newer than Windows NT 3.1
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Built with mingw-w64 and run under Wine by tools/mklocinf.py; one line per
 * answer: LCID LCTYPE and the characters in hexadecimal.
 */
#include <windows.h>
#include <stdio.h>

int main(void)
{
    static const DWORD T[] = {
        0x1004, 0x1005, 0x1006, 0x1007, 0x1008, 0x1009, 0x100A, 0x100B, 0x100C, 0x100D, 0x100E, 0x100F, 0x1010, 0x1011, 0x1012, 0x1013, 0x1014,
        0x58, 0x5B, 0x5D, 0x5E, 0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x6B, 0x6C, 0x6D, 0x6E,
        0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x7B };
    DWORD l, i; WCHAR b[256]; int n, k;
    for (l = 1; l < 0x10000; l++) {
        if ((l & 0x3FF) == 0x7F || !(l & 0x3FF) || (l >> 10) == 0 && l > 0xFF) continue;
        if (!GetLocaleInfoW(l, 0x1004, b, 256)) continue;
        for (i = 0; i < sizeof T / sizeof T[0]; i++) {
            n = GetLocaleInfoW(l, T[i], b, 256);
            if (!n) continue;
            printf("%04lx %04lx", l, T[i]);
            if (T[i] != 0x58) n--;                      /* a text: without its end; the font signature is 16 words */
            for (k = 0; k < n; k++) printf(" %04x", b[k]);
            printf("\n");
        }
    }
    return 0;
}
