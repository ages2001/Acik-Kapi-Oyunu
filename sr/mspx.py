#!/usr/bin/env python3
"""mspx.py FILE.msp [TABLE] : the transforms of a patch: their tables; TABLE: that table's stream decoded with the string pool (rows as in the transform)"""
import olefile, sys, struct
B = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._'
def dec(n):
    o = ''
    for c in n:
        c = ord(c)
        if 0x3800 <= c < 0x4800: c -= 0x3800; o += B[c & 63] + B[c >> 6]
        elif 0x4800 <= c < 0x4840: o += B[c - 0x4800]
        elif c == 0x4840: o += '!'
        else: o += chr(c)
    return o
f = olefile.OleFileIO(sys.argv[1]); want = sys.argv[2] if len(sys.argv) > 2 else None
tr = {}
for e in f.listdir():
    if len(e) == 2: tr.setdefault(e[0], {})[dec(e[1])] = '/'.join(e), e
for t, s in tr.items():
    print('== transform', repr(t), len(s), 'streams')
    if not want: print('   ', ' '.join(sorted(s))); continue
    if '!' + want not in s: continue
    pool = f.openstream(s['!_StringPool'][1]).read(); data = f.openstream(s['!_StringData'][1]).read()
    strs = ['']; o = 0; i = 4; 
    while i < len(pool):
        ln, rc = struct.unpack_from('<HH', pool, i); i += 4
        if ln == 0 and rc: ln = struct.unpack_from('<I', pool, i)[0]; i += 4
        strs.append(data[o:o + ln].decode('latin1')); o += ln
    d = f.openstream(s['!' + want][1]).read()
    big = struct.unpack_from('<I', pool, 0)[0] >> 31
    print('strings', len(strs), 'big refs', big, 'stream', len(d)); print(d[:400].hex(' ', 2))
    if '!_Columns' in s:
        c = f.openstream(s['!_Columns'][1]).read(); print('_Columns', len(c))
    k = 0
    vals = struct.unpack('<%dH' % (len(d) // 2), d[:len(d) // 2 * 2])
    print([strs[v] if v < len(strs) else v for v in vals][:120])
