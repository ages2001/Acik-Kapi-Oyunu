#!/usr/bin/env python3
"""prepno.py - the number of this RetroExtender's way of preparing programs
by the Retro Driver Consortium (initial development: ages2001)

    tools/prepno.py OUT.h          (build.sh calls it; OUT.h is only written when the number changes)

A program REXLDR has prepared stays as it is until REX prepares programs in
another way.  The number says when that is so: a sum over everything that
decides what a prepared file looks like - the patcher, the loader, the lists
of functions and of ordinals REXSHIM / REXUNI offer or take over, and the runtime DLLs that go
beside programs.  A fix inside a function of REXSHIM does not change it: the
new REXSHIM.DLL is only copied.  (Before, every new REXSHIM.DLL had every
program and all its runtime DLLs prepared again: several minutes for a .NET
program on NT 3.1 in QEMU.)
"""
import glob, os, re, sys, zlib
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def files(*pats):
    out = []
    for p in pats: out += glob.glob(os.path.join(R, p))
    return sorted(set(out))
def code(t):
    t = re.sub(r'/\*.*?\*/', ' ', t, flags=re.S)          # comments and white space do not count
    return re.sub(r'\s+', ' ', t)
h = 0
for f in files('src/loader/*.[ch]', 'src/core/rexpe.[ch]', 'src/common/*.h', 'include/rexapis.h', 'include/rexuniapis.h', 'include/rexbulk.h', 'include/rexdlls.h', 'include/rexhash.h', 'include/rexordmap.h', 'include/rexords.h', 'include/rexcorel.h'):
    h = zlib.crc32((os.path.basename(f) + code(open(f, encoding='latin-1').read())).encode('latin-1'), h)
for f in files('src/shim/exports.txt', 'src/uni/exports.txt', 'src/uni/*.txt', 'runtime/rosrt/*', 'runtime/PACKS.INI', 'catalog/*.INI', 'catalog/*.ini'):
    if os.path.isfile(f): h = zlib.crc32(open(f, 'rb').read(), zlib.crc32(os.path.basename(f).encode(), h))
s = '/* made by tools/prepno.py */\n#define REX_PREPNO "%08X"\n' % (h or 1)
o = sys.argv[1]
if not os.path.exists(o) or open(o).read() != s: open(o, 'w').write(s); print('prepno: %08X' % h)
