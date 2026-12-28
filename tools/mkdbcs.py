#!/usr/bin/env python3
# mkdbcs.py - the two-byte code pages (runtime/rosrt/rexdbcs.dat, src/common/rexdbcs.h) from Wine's nls/c_*.nls
# by the Retro Driver Consortium (initial development: ages2001)
#
#   python3 -I tools/mkdbcs.py WINE_SOURCE/nls
#
# Windows NT 3.1 - 4.0 and 95 have only the code pages of their language; a set-up
# made on a Chinese or Japanese system converts even its English names with one of
# these.  REXCORE reads the file when the system refuses such a page.
#
# The file (little endian):  "REXDBCS1", DWORD pages, then for each page 40 bytes
#   WORD page, tables, WORD default character (as in the page), its Unicode, Unicode default, its character,
#   BYTE ranges of first bytes[12], DWORD offset of the single bytes (256 WORDs), of the table numbers (256 BYTEs, 0: no first byte),
#   of the tables (256 WORDs each), DWORD number of exceptions; the exceptions (WORD Unicode, WORD character) follow the tables.
# The way back is made from the tables: the lowest character that gives a letter, unless an exception names another one.
import os, struct, sys
P = (932, 936, 949, 950, 1361)
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def wine(f):
    d = open(f, 'rb').read(); w = struct.unpack('<%dH' % (len(d) // 2), d)
    h = w[0]; assert h == 13 and w[2] == 2
    lead = d[14:26]; p = h
    wt = p + w[p] + 1                                   # the table Unicode -> page
    p += 1; sb = w[p:p + 256]; p += 256
    if w[p]: p += 256
    p += 1; assert w[p]; base = p + 1
    off = w[base:base + 256]
    return w[1], w[3:7], lead, sb, off, w[base:], w[wt:wt + 65536]
body = b''; heads = []; names = []
off0 = 12 + 40 * len(P)
for cp in P:
    page, dfl, lead, sb, off, t, back = wine(os.path.join(sys.argv[1], 'c_%d.nls' % cp)); assert page == cp and len(back) == 65536
    ix = [0] * 256; tabs = []
    for l in range(256):
        if off[l]: tabs.append(t[off[l]:off[l] + 256]); ix[l] = len(tabs)
    rng = [i for a, b in zip(lead[::2], lead[1::2]) if a for i in range(a, b + 1)]
    assert [l for l in range(256) if ix[l]] == rng, cp
    # the way back as REXCORE makes it
    r = [dfl[0]] * 65536; seen = bytearray(65536)
    def put(u, c):
        if not seen[u]: seen[u] = 1; r[u] = c
    for b in range(256):
        if not ix[b]: put(sb[b], b)
    for l in range(256):
        if ix[l]:
            for b in range(1, 256):
                if tabs[ix[l] - 1][b] != dfl[1]: put(tabs[ix[l] - 1][b], l << 8 | b)
    ex = [(u, back[u]) for u in range(65536) if back[u] != r[u]]
    o = off0 + len(body)
    b = struct.pack('<256H', *sb) + bytes(ix) + b''.join(struct.pack('<256H', *x) for x in tabs) + b''.join(struct.pack('<HH', *x) for x in ex)
    heads.append(struct.pack('<6H12s4I', cp, len(tabs), *dfl, lead, o, o + 512, o + 768, len(ex)))
    body += b + b'\0' * (-len(b) % 4); names.append((cp, lead, dfl))
    print('%d: %d tables, %d exceptions, default %04X/%04X' % (cp, len(tabs), len(ex), dfl[0], dfl[1]), file=sys.stderr)
open(os.path.join(here, 'runtime/rosrt/rexdbcs.dat'), 'wb').write(b'REXDBCS1' + struct.pack('<I', len(P)) + b''.join(heads) + body)
with open(os.path.join(here, 'src/common/rexdbcs.h'), 'w', newline='\n') as h:
    h.write('''/*
 * rexdbcs.h - the two-byte code pages RetroExtender has for systems without them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Made by tools/mkdbcs.py; do not edit.  The tables are in ROSRT\\REXDBCS.DAT.
 */
#ifndef REXDBCS_H
#define REXDBCS_H
static const struct { unsigned short cp, dfl; unsigned char lead[12]; } rexdb_cp[] = {
''')
    for cp, lead, dfl in names: h.write('    { %d, 0x%04X, { %s } },\n' % (cp, dfl[0], ', '.join('0x%02X' % x for x in lead)))
    h.write('''    { 0, 0, { 0 } } };
static int rexdb_find(unsigned cp) { int i; for (i = 0; rexdb_cp[i].cp; i++) if (rexdb_cp[i].cp == cp) return i; return -1; }
#endif
''')
