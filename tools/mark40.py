#!/usr/bin/env python3
"""mark40.py - marks a program of REX as one made for Windows 4.0
by the Retro Driver Consortium (initial development: ages2001)

    tools/mark40.py FILE.EXE...        (build.sh, REXRUND.EXE)

REXRUND runs the DLLs of other programs, as RUNDLL32 does, and RUNDLL32 is a
program of Windows 4.0: the dialogs of such a DLL have the colours of Windows
95.  REXSHIM reads what a program was made for from the word pair at 0x38 of
the DOS header, where REXLDR keeps it when it lowers a subsystem version
(rexpe_lower_subsystem, rexsh_app40).  REXRUND itself is linked for 3.10.
"""
import struct, sys
for f in sys.argv[1:]:
    d = bytearray(open(f, 'rb').read())
    if d[:2] != b'MZ' or struct.unpack_from('<I', d, 60)[0] < 0x40: sys.exit('mark40: %s' % f)
    struct.pack_into('<HH', d, 0x38, 0, 4); open(f, 'wb').write(d)
