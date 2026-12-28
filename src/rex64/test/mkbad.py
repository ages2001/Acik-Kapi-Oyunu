#!/usr/bin/env python3
"""mkbad.py - REX64: damaged copies of an x64 program that REX64.EXE has to refuse
by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
    mkbad.py HELLO64.EXE OUT          OUT0.EXE ... and OUT.BAT, which starts them all
The first six are the cases of the tests of the REX64-M3 study (Copyright (C) 2026 ages2001, GPL-2.0)."""
import struct, sys
d = open(sys.argv[1], 'rb').read(); o = struct.unpack_from('<I', d, 60)[0]; dd = o + 24 + 112; sec = o + 24 + struct.unpack_from('<H', d, o + 20)[0]
def rva2off(r):
    for i in range(struct.unpack_from('<H', d, o + 6)[0]):
        vs, va, rs, ro = struct.unpack_from('<4I', d, sec + 40 * i + 8)
        if va <= r < va + max(vs, rs): return ro + r - va
imp = rva2off(struct.unpack_from('<I', d, dd + 8)[0])
CASES = [('machine is not x64', o + 4, 'H', 0x14c), ('header of a PE32 file', o + 24, 'H', 0x10b), ('relocations outside', dd + 40, 'I', 0xffffffff), ('imports outside', dd + 8, 'I', 0xffffffff), ('import size too large', dd + 12, 'I', 0xffffffff),
         ('image of 2 GB', o + 24 + 56, 'I', 0x7fffffff), ('entry point outside', o + 24 + 16, 'I', 0x7ffffff0), ('headers larger than the image', o + 24 + 60, 'I', 0x7ffffff0), ('section outside', sec + 12, 'I', 0xfffff000), ('section size wraps', sec + 8, 'I', 0xfffff000),
         ('name of a DLL outside', imp + 12, 'I', 0x7fffff00), ('import table outside', imp + 16, 'I', 0x7fffff00), ('number of directories', o + 24 + 108, 'I', 0x40000000), ('cut off', None, 0, 0)]
b = ['@echo off']
for i, (t, at, f, v) in enumerate(CASES):
    x = bytearray(d); x = x[:len(x) // 2] if at is None else x
    if at is not None: struct.pack_into('<' + f, x, at, v)
    open('%s%d.EXE' % (sys.argv[2], i), 'wb').write(x); n = sys.argv[2].split('/')[-1]
    b += ['echo -- %s' % t, '%%REX64%% %%BADDIR%%%s%d.EXE' % (n, i), 'echo exit code %ERRORLEVEL%', '%%REX64%% /L %%BADDIR%%%s%d.EXE' % (n, i)]
open(sys.argv[2] + '.BAT', 'w', newline='\r\n').write('\n'.join(b) + '\n')
