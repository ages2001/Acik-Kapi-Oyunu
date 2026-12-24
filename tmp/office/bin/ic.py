#!/usr/bin/env python3
"""ic.py FILE... : imports (and delay imports) of PE files that neither NT 3.1, ROSRT (ReactOS DLLs), VCRT, REXSHIM nor DLLs beside the file have;
 S: = REXSHIM has only a 'not available' stub (and no ROSRT DLL).  -a : also list which side serves each DLL"""
import pefile, gzip, sys, re, os
R = os.environ.get('REPO', '/home/claude/wt/office') + '/'
nt = {}; cur = None
for l in gzip.open(R + 'tools/osexp/nt31.gz', 'rt').read().splitlines():
    if l.startswith('['): cur = l.strip('[] ').lower(); nt[cur] = set(); continue
    m = re.match(r'(\S+\.\w+):?\s*(.*)', l) if cur is None else None
    if m: nt[m[1].lower()] = set(m[2].split()); continue
    if cur: nt[cur].update(l.split())
def exps(f):                                     # (own reader: pefile stops at a few thousand ordinals)
    import struct
    d = open(f, 'rb').read(); s = set()
    try:
        e = struct.unpack_from('<I', d, 0x3c)[0]; o = e + 24; ns = struct.unpack_from('<H', d, e + 6)[0]; so = struct.unpack_from('<H', d, e + 20)[0]
        S = [struct.unpack_from('<8sIIII', d, o + so + 40 * i) for i in range(ns)]
        def off(r):
            for n, vs, va, rs, rp in S:
                if va <= r < va + max(vs, rs): return rp + r - va
            return r
        x = struct.unpack_from('<I', d, o + (96 if struct.unpack_from('<H', d, o)[0] == 0x10b else 112))[0]
        if not x: return s
        base, nf, nn, af, an, ao = struct.unpack_from('<IIIIII', d, off(x) + 16); fo = off(af)
        for i in range(nf):
            if struct.unpack_from('<I', d, fo + 4 * i)[0]: s.add('#%d' % (base + i))
        for i in range(nn):
            q = off(struct.unpack_from('<I', d, off(an) + 4 * i)[0]); s.add(d[q:d.index(b'\0', q)].decode('latin1'))
    except struct.error: pass
    return s
sh = exps(R + 'bin/x86/REXSHIM.dll') | exps(R + 'bin/x86/REXCORE.dll')
sh = {x for x in sh if not x.startswith('#')}
bulk = set(re.findall(r'^(\S+)\s+rex[bg]_', open(R + 'src/shim/exports.txt').read(), re.M))
ros = {f.lower(): exps(R + 'runtime/rosrt/' + f) for f in os.listdir(R + 'runtime/rosrt') if f.lower().endswith('.dll')}
vc = {}
for l in open(R + 'runtime/vcrt/VCRT.INI', errors='replace'):
    m = re.match(r'([^=;\[]+)=(\S+)', l)
    if m and os.path.exists(R + 'runtime/vcrt/' + m[2]): vc[m[1].strip().lower()] = R + 'runtime/vcrt/' + m[2]
altd = {m[0].lower(): m[1].lower() for m in re.findall(r'\{\s*"(ws2_32\.dll|dwrite\.dll)",\s*"([^"]+)"\s*\}', open(R + 'include/rexdlls.h').read())}
missd = {m[0].lower(): m[1].lower() for m in re.findall(r'\{\s*"([^"]+)",\s*"([^"]+)"\s*\}', open(R + 'include/rexdlls.h').read())}
ords = {}
for m in re.findall(r'\{\s*"([^"]+)",\s*(\d+),\s*"([^"]+)"\s*\}', open(R + 'include/rexordmap.h').read()): ords[(m[0].lower(), int(m[1]))] = m[2]
for m in re.findall(r'\{\s*"([^"]+)",\s*(\d+),\s*"([^"]+)"\s*\}', open(R + 'include/rexords.h').read()): ords[(m[0].lower(), int(m[1]))] = m[2]
cache = {}
given = {re.sub(r'(_\d+)+$', '', os.path.basename(a).lower()): a for a in sys.argv[1:] if not a.startswith('-') and os.path.exists(a)}
for f in [a for a in sys.argv[1:] if not a.startswith('-') and os.path.exists(a)]:
    try: p = pefile.PE(f, fast_load=True); p.parse_data_directories([1, 13])
    except Exception as e: print(os.path.basename(f), 'not a PE:', e); continue
    here = {x.lower(): os.path.join(os.path.dirname(f) or '.', x) for x in os.listdir(os.path.dirname(f) or '.')}
    for attr in ('DIRECTORY_ENTRY_IMPORT', 'DIRECTORY_ENTRY_DELAY_IMPORT'):
        for e in getattr(p, attr, []):
            d = e.dll.decode().lower(); d0 = d if '.' in d else d + '.dll'; have = nt.get(altd.get(d0, d0), set()); side = 'NT' if altd.get(d0, d0) in nt else ''
            if d0 in here: have = exps(here[d0]) if d0 not in cache else cache[d0]; side = 'own'; cache[d0] = have
            elif d0 in given: have = exps(given[d0]) if d0 not in cache else cache[d0]; side = 'own'; cache[d0] = have
            elif d0 in vc: have = exps(vc[d0]) if d0 not in cache else cache[d0]; side = 'VCRT'; cache[d0] = have
            miss = []; st = []
            for i in e.imports:
                n = i.name.decode() if i.name else '#%d' % i.ordinal
                if n in have: continue
                if d0 in ros and n in ros[d0]: side = 'ROSRT'; continue
                n2 = n if i.name else ords.get((d0, i.ordinal), n)
                if n2 in sh: st.append(n2) if n2 in bulk else None; side = side or 'SHIM'; continue
                miss.append(n2 if n2 == n else '%s=%s' % (n, n2))
            t = '%s %s%s' % (os.path.basename(f), 'delay ' if 'DELAY' in attr else '', d)
            if '-a' in sys.argv: t += ' <%s>' % side
            nodll = not side or (side == 'SHIM' and d0 not in missd and d0 not in nt)
            if miss or st or nodll or '-a' in sys.argv: print(t, 'NO DLL' if nodll else '', 'MISSING ' + ' '.join(miss) if miss else '', 'S: ' + ' '.join(st) if st else '')
