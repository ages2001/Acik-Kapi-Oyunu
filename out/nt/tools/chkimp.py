#!/usr/bin/env python3
"""chkimp.py FILE [DIR...] : what of FILE's import table the system DLLs of NT 4.0 (/tmp/nt/sys4), REXSHIM / REXUNI and the DLLs in DIR do not export"""
import sys, os, pefile
sysd = os.environ.get('SYSDIR', '/tmp/nt/sys4'); R = '/home/claude/wt/nt/'
def exps(f):
    """names and ordinals of a DLL's exports (read here: pefile stops after 8192 names)"""
    import struct
    p = pefile.PE(f, fast_load=True); D = p.OPTIONAL_HEADER.DATA_DIRECTORY[0]
    if not D.VirtualAddress: p.close(); return (set(), set())
    b = p.get_data(D.VirtualAddress, 40); base, nf, nn, af, an, ao = struct.unpack_from('<IIIIII', b, 16)
    names = struct.unpack('<%dI' % nn, p.get_data(an, 4 * nn)) if nn else (); fn = struct.unpack('<%dI' % nf, p.get_data(af, 4 * nf)) if nf else ()
    r = ({p.get_string_at_rva(x).decode('latin-1') for x in names}, {base + i for i, v in enumerate(fn) if v}); p.close()
    return r
dirs = sys.argv[2:] + [os.path.dirname(sys.argv[1]), sysd, R + 'bin/x86', R + 'runtime/rosrt']
idx = {}
for d in reversed(dirs):
    for f in os.listdir(d or '.'): idx[f.lower()] = os.path.join(d, f)
p = pefile.PE(sys.argv[1], fast_load=True); p.parse_data_directories([1]); C = {}
for d in getattr(p, 'DIRECTORY_ENTRY_IMPORT', []):
    n = d.dll.decode().lower(); f = idx.get(n)
    if not f: print('no such DLL here: ' + n); continue
    if n not in C: C[n] = exps(f)
    miss = [i.name.decode() if i.name else '#%d' % i.ordinal for i in d.imports if (i.name.decode() not in C[n][0] if i.name else i.ordinal not in C[n][1])]
    print('%-16s %3d functions from %s%s' % (n, len(d.imports), f, '   MISSING: ' + ' '.join(miss) if miss else ''))
