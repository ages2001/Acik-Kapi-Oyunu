#!/usr/bin/env python3
"""chkrt.py [FILE...] : imports of the runtime DLLs (or FILEs) that on NT 4.0 (SYSDIR) nobody has: not the DLL that is used there (the
system's, or the runtime's where ROSRT.INI says so), not REXSHIM / REXCORE"""
import sys, os, pefile, subprocess
sysd = os.environ.get('SYSDIR', '/tmp/nt/sys4'); R = '/home/claude/wt/nt/'; RT = R + 'runtime/rosrt/'
def exps(f):
    """names and ordinals of a DLL's exports (read here: pefile stops after 8192 names)"""
    import struct
    p = pefile.PE(f, fast_load=True); D = p.OPTIONAL_HEADER.DATA_DIRECTORY[0]
    if not D.VirtualAddress: p.close(); return (set(), set())
    b = p.get_data(D.VirtualAddress, 40); base, nf, nn, af, an, ao = struct.unpack_from('<IIIIII', b, 16)
    names = struct.unpack('<%dI' % nn, p.get_data(an, 4 * nn)) if nn else (); fn = struct.unpack('<%dI' % nf, p.get_data(af, 4 * nf)) if nf else ()
    r = ({p.get_string_at_rva(x).decode('latin-1') for x in names}, {base + i for i, v in enumerate(fn) if v}); p.close()
    return r
ini = subprocess.run(['python3', R + 'tools/mkpkg.py', '--rosrt-ini', RT], capture_output=True, text=True).stdout
copy = {}; sec = ''
for l in ini.splitlines():
    l = l.strip()
    if l.startswith('['): sec = l
    elif sec == '[copy]' and '=' in l and not l.startswith(';'): k, v = l.split('=', 1); copy[k.lower()] = v
sysf = {f.lower(): os.path.join(sysd, f) for f in os.listdir(sysd)}; rt = {f.lower(): RT + f for f in os.listdir(RT)}; C = {}
def ex(f):
    if f not in C: C[f] = exps(f)
    return C[f]
def used(n):
    if n in copy and n in rt and (n not in sysf or (copy[n] and copy[n] not in ex(sysf[n])[0])): return rt[n]
    return sysf.get(n)
shim = ex(R + 'bin/x86/REXSHIM.dll')[0] | ex(R + 'bin/x86/REXCORE.dll')[0]
print('runtime DLLs used here:', ' '.join(sorted(n for n in copy if used(n) == rt.get(n))))
for f in sys.argv[1:] or [rt[x] for x in sorted(rt) if x.endswith(('.dll', '.exe'))]:
    b = os.path.basename(f).lower()
    if not sys.argv[1:] and b in copy and used(b) != rt.get(b): continue
    p = pefile.PE(f, fast_load=True); p.parse_data_directories([1, 13]); out = []
    for d in list(getattr(p, 'DIRECTORY_ENTRY_IMPORT', [])) + list(getattr(p, 'DIRECTORY_ENTRY_DELAY_IMPORT', [])):
        n = d.dll.decode().lower(); u = used(n); e = ex(u) if u else (set(), set())
        m = [i.name.decode() if i.name else '#%d' % i.ordinal for i in d.imports if (i.name.decode() not in e[0] and i.name.decode() not in shim) if i.name or i.ordinal not in e[1]] if u else \
            [i.name.decode() if i.name else '#%d' % i.ordinal for i in d.imports if not i.name or i.name.decode() not in shim]
        if m: out.append('%s%s: %s' % (n, '' if u else ' (NO SUCH DLL)', ' '.join(m)))
    p.close()
    if out: print(b + '\n   ' + '\n   '.join(out))
