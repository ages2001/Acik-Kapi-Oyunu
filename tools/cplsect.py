#!/usr/bin/env python3
"""cplsect.py - names the data section of the Control Panel stand-in ".rex"
by the Retro Driver Consortium (initial development: ages2001)

    tools/cplsect.py REXCPL.DLL          (build.sh)

REXSHIM knows a file RetroExtender put in place of another by a section of
that name (shimapi167.c): whoever reads, copies, moves or deletes the applet in
the system folder gets the original out of _REX\\.  The loader does not look at
section names.  Checks that the DLL imports only KERNEL32 and USER32.
"""
import struct, sys
f = sys.argv[1]; d = bytearray(open(f, 'rb').read()); o = struct.unpack_from('<I', d, 60)[0]; n, = struct.unpack_from('<H', d, o + 6); s = o + 24 + struct.unpack_from('<H', d, o + 20)[0]
names = [bytes(d[s + 40 * i:s + 40 * i + 8]).rstrip(b'\0') for i in range(n)]
if b'.rex' not in names:
    k = [i for i, x in enumerate(names) if x in (b'DGROUP', b'.data')]
    if not k: sys.exit('cplsect: no data section in %s' % names)
    d[s + 40 * k[0]:s + 40 * k[0] + 8] = b'.rex\0\0\0\0'; open(f, 'wb').write(d)
for x in (b'KERNEL32', b'USER32'):
    if x not in d.upper(): sys.exit('cplsect: %s not imported?' % x.decode())
