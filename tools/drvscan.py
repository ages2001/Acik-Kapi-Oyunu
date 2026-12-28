#!/usr/bin/env python3
"""drvscan.py - which kernel functions do the drivers of today's programs need,
and which of them do the old systems and REXK.SYS not have?

by the Retro Driver Consortium (initial development: ages2001)

    drvscan.py exports SYSTEM MODULE=FILE...   the names a system's kernel files export
                                     -> catalog/KERNEXP.TXT (names only; SYSTEM: nt31 nt351 nt4 w2k xp;
                                     MODULE: ntoskrnl hal ndis scsiport tdi videoprt fltmgr ...)
    drvscan.py scan PATH...          every x86 driver in these files and folders - also one that
                                     lies unpacked inside a program (Process Explorer, GPU-Z) -
                                     with the functions missing on each system
    drvscan.py rank PATH...          the missing functions by number of drivers

A function counts as there when the system exports it, or when REXK has its own
version (I, J in src/kernel/rexk_names.txt) or reaches it through NTDLL's number
(Z).  F and D names are the system's own: REXK only passes them on.
"""
import os, struct, sys, collections
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KEXP = os.path.join(HERE, 'catalog', 'KERNEXP.TXT')
SYSTEMS = ['nt31', 'nt351', 'nt4', 'w2k', 'xp']
ALIAS = {'ntkrnlpa.exe': 'ntoskrnl', 'ntkrnlmp.exe': 'ntoskrnl', 'ntoskrnl.exe': 'ntoskrnl', 'hal.dll': 'hal'}

class PE:
    def __init__(s, b):
        s.b = b; p, = struct.unpack_from('<I', b, 60)
        if b[:2] != b'MZ' or p > len(b) - 248 or b[p:p + 4] != b'PE\0\0': raise ValueError('no PE')
        s.p = p; s.mach, s.ns = struct.unpack_from('<HH', b, p + 4); so, = struct.unpack_from('<H', b, p + 20)
        s.magic, = struct.unpack_from('<H', b, p + 24); s.sub, = struct.unpack_from('<H', b, p + 24 + 68)
        s.dirs = p + 24 + (96 if s.magic == 0x10b else 112); s.secs = []
        for i in range(s.ns):
            o = p + 24 + so + 40 * i; s.secs.append(struct.unpack_from('<IIII', b, o + 8))
        s.size = max([r + z for v, a, z, r in s.secs if z] or [0])
        if not 0 < s.ns <= 96 or s.size < 512: raise ValueError('no sections')
    def off(s, rva):
        for vs, va, rs, rp in s.secs:
            if va <= rva < va + max(vs, rs) and rva - va < rs: return rp + rva - va
        raise ValueError('rva %x' % rva)
    def str(s, rva):
        o = s.off(rva); return s.b[o:s.b.index(b'\0', o)].decode('latin-1')
    def dir(s, n): return struct.unpack_from('<II', s.b, s.dirs + 8 * n)
    def imports(s):
        rva, _ = s.dir(1); r = []
        if not rva: return r
        o = s.off(rva)
        while True:
            it, _, _, nm, iat = struct.unpack_from('<IIIII', s.b, o); o += 20
            if not nm: break
            dll = s.str(nm).lower(); t = s.off(it or iat)
            while True:
                v, = struct.unpack_from('<I', s.b, t); t += 4
                if not v: break
                r.append((dll, '#%d' % (v & 0xffff) if v & 0x80000000 else s.str(v + 2)))
        return r
    def exports(s):
        rva, _ = s.dir(0); o = s.off(rva); n, = struct.unpack_from('<I', s.b, o + 24); names, = struct.unpack_from('<I', s.b, o + 32)
        t = s.off(names); return sorted(s.str(struct.unpack_from('<I', s.b, t + 4 * i)[0]) for i in range(n))

def drivers(path):
    """(name, PE) of every native x86 image in a file: the file itself, or one inside it"""
    b = open(path, 'rb').read(); i = b.find(b'MZ')
    while i >= 0:
        try:
            q, = struct.unpack_from('<I', b, i + 60)
            if q < 4096 and b[i + q:i + q + 4] == b'PE\0\0' and struct.unpack_from('<H', b, i + q + 4)[0] == 0x14c and struct.unpack_from('<H', b, i + q + 24 + 68)[0] == 1:
                e = PE(b[i:]); e.imports()
                if e.imports(): yield (path if not i else '%s@%x' % (path, i)), e
        except (struct.error, ValueError, IndexError): pass
        i = b.find(b'MZ', i + 2)

def files(paths):
    for p in paths:
        if os.path.isdir(p):
            for d, _, fs in sorted(os.walk(p)):
                for f in sorted(fs): yield os.path.join(d, f)
        else: yield p

def load():
    r = collections.defaultdict(dict); k = None
    for l in open(KEXP):
        l = l.rstrip('\r\n')
        if l.startswith('['): s, m = l[1:-1].split(); k = r[s].setdefault(m, set())
        elif l and l[0] != '#': k.update(l.split())
    return r
def rexk():
    r = {}
    for l in open(os.path.join(HERE, 'src', 'kernel', 'rexk_names.txt')):
        w = l.split()
        if len(w) > 1 and w[0] in 'FIDJZ': r[w[1]] = w[0]
    t = open(os.path.join(HERE, 'src', 'loader', 'rexsys.c'), encoding='latin-1').read(); t = t[t.index('rexk_data_made('):]      # data REXK makes itself
    for n in t[:t.index('NULL')].split('"')[1::2]: r[n] = 'J'
    return r
def missing(e, exp, rk, sysname):
    out = []
    for dll, fn in e.imports():
        m = ALIAS.get(dll, dll.rsplit('.', 1)[0]); have = exp[sysname]
        if m in ('ntoskrnl', 'hal'):
            if fn in have.get('ntoskrnl', ()) or fn in have.get('hal', ()) or rk.get(fn) in ('I', 'J', 'Z'): continue
            out.append(fn)
        elif rk.get(fn) == 'I' or m == 'rexk': continue            # REXK puts its own in (rexsys.c, RXFX)
        elif m not in have: out.append(m.upper() + '!')
        elif fn not in have[m] and not fn.startswith('#'): out.append('%s!%s' % (m.upper(), fn))
    return sorted(set(out))

def main(a):
    if len(a) > 2 and a[0] == 'exports':
        exp = load() if os.path.exists(KEXP) else collections.defaultdict(dict)
        for x in a[2:]: m, f = x.split('=', 1); exp[a[1]][m] = set(PE(open(f, 'rb').read()).exports())
        with open(KEXP, 'w') as o:
            o.write('# KERNEXP.TXT - names the kernel files of the old systems export (tools/drvscan.py exports)\n# by the Retro Driver Consortium (initial development: ages2001)\n')
            for s in SYSTEMS:
                for m in sorted(exp.get(s, {})):
                    o.write('\n[%s %s]\n' % (s, m)); line = ''
                    for n in sorted(exp[s][m]):
                        if len(line) + len(n) > 150: o.write(line.strip() + '\n'); line = ''
                        line += n + ' '
                    o.write(line.strip() + '\n')
        return
    if len(a) < 2 or a[0] not in ('scan', 'rank'): sys.exit(__doc__)
    exp, rk, cnt, seen = load(), rexk(), collections.defaultdict(lambda: collections.defaultdict(set)), set()
    for f in files(a[1:]):
        for name, e in drivers(f):
            k = tuple(e.imports())
            if k in seen: continue
            seen.add(k)
            if a[0] == 'scan': print('%s  (%d functions)' % (name, len(k)))
            for s in SYSTEMS:
                m = missing(e, exp, rk, s)
                for x in m: cnt[x][s].add(name)
                if a[0] == 'scan': print('  %-6s %3d  %s' % (s, len(m), ' '.join(m)))
    if a[0] == 'rank':
        for x in sorted(cnt, key=lambda x: (-max(len(v) for v in cnt[x].values()), x)): print('%-44s %s' % (x, ' '.join('%s:%d' % (s, len(cnt[x][s])) for s in SYSTEMS if s in cnt[x])))
main(sys.argv[1:])
