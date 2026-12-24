#!/usr/bin/env python3
"""sub31.py FILE... - set the subsystem version of test programs to 3.10 (NT 3.1 loads no higher one)"""
import sys, struct
for f in sys.argv[1:]:
    b = bytearray(open(f, 'rb').read()); pe = struct.unpack_from('<I', b, 0x3c)[0]
    struct.pack_into('<HH', b, pe + 24 + 48, 3, 10); struct.pack_into('<HH', b, pe + 24 + 40, 1, 0)
    open(f, 'wb').write(b)
