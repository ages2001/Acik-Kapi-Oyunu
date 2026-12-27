#!/usr/bin/env python3
# mksbcs.py - the upper halves of the one-byte code pages (src/common/rexsbcs.h), from Python's codecs
# by the Retro Driver Consortium (initial development: ages2001)
#
#   python3 -I tools/mksbcs.py > src/common/rexsbcs.h
#
# Windows NT 3.1 has the four or five code pages of its language (437, 850,
# 1252, 10000 in the English one).  A place that means nothing is 0; in the
# pages 125x the unused places 80h - 9Fh are the control letters there, as
# Windows has them.
P = {437: 'cp437', 720: 'cp720', 737: 'cp737', 775: 'cp775', 850: 'cp850', 852: 'cp852', 855: 'cp855', 857: 'cp857', 858: 'cp858', 860: 'cp860', 861: 'cp861', 862: 'cp862', 863: 'cp863', 864: 'cp864', 865: 'cp865', 866: 'cp866', 869: 'cp869', 874: 'cp874',
     1250: 'cp1250', 1251: 'cp1251', 1252: 'cp1252', 1253: 'cp1253', 1254: 'cp1254', 1255: 'cp1255', 1256: 'cp1256', 1257: 'cp1257', 1258: 'cp1258', 10000: 'mac_roman', 10006: 'mac_greek', 10007: 'mac_cyrillic', 10029: 'mac_latin2', 10079: 'mac_iceland', 10081: 'mac_turkish',
     20866: 'koi8_r', 21866: 'koi8_u', 28591: 'iso8859_1', 28592: 'iso8859_2', 28593: 'iso8859_3', 28594: 'iso8859_4', 28595: 'iso8859_5', 28596: 'iso8859_6', 28597: 'iso8859_7', 28598: 'iso8859_8', 28599: 'iso8859_9', 28603: 'iso8859_13', 28605: 'iso8859_15'}
# where Windows has another letter than the codec (its tables are older; seen with src/test/cptest.c under Wine)
W = {10000: {0xBD: 0x2126},
     10006: {0x9C: 0x00AD, 0xAF: 0x0387, 0xFF: 0xF8A0},
     10007: {0xA2: 0x00A2, 0xB6: 0x2202, 0xFF: 0x00A4},
     10079: {0xBD: 0x2126, 0xDB: 0x00A4},
     10081: {0xBD: 0x2126},
     21866: {0xAE: 0x045E, 0xBE: 0x040E},
     28597: {0xA1: 0x02BD, 0xA2: 0x02BC, 0xA4: 0xF7C2, 0xA5: 0xF7C3, 0xAA: 0xF7C4},
     28598: {0xAF: 0x203E, 0xFD: 0xF7BF, 0xFE: 0xF7C0}}
print('''/*
 * rexsbcs.h - the one-byte code pages, for systems that do not have them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Made by tools/mksbcs.py; do not edit.  20127 (ASCII) has no table: its
 * upper half is empty.  With REXSBCS_NAMES only the list of the pages.
 */
#ifndef REXSBCS_H
#define REXSBCS_H
static const unsigned short rexsb_cp[] = {''')
k = sorted(P); print('    ' + ', '.join(map(str, k)) + ', 20127, 0 };')
print('static int rexsb_find(unsigned cp) { int i; for (i = 0; rexsb_cp[i]; i++) if (rexsb_cp[i] == cp) return i; return -1; }')
print('#ifndef REXSBCS_NAMES\nstatic const unsigned short rexsb_up[][128] = {')
for c in k:
    v = []
    for b in range(128, 256):
        try: u = ord(bytes([b]).decode(P[c]))
        except UnicodeDecodeError: u = b if 1250 <= c <= 1258 and b < 160 else 0
        u = W.get(c, {}).get(b, u)
        v.append(u if u < 65536 else 0)
    print('    /* %d */ { %s },' % (c, ','.join('0x%X' % x if x > 9 else str(x) for x in v)))
print('''    { 0 } };
static unsigned short rexsb_to(int p, unsigned char c) { return c < 0x80 ? c : rexsb_up[p][c - 0x80]; }                    /* 0: nothing there (or the letter 0 itself) */
static int rexsb_from(int p, unsigned short w) { int i; if (w < 0x80) return w; for (i = 0; i < 128; i++) if (rexsb_up[p][i] == w) return 0x80 + i; return -1; }        /* -1: the page does not have it */
#endif
#endif''')
