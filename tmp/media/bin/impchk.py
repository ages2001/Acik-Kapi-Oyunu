"""impchk.py FILE.EXE... : imports neither NT 3.1 nor REX (REXSHIM, REXCORE, REXNET, REXDX, the runtime DLLs) has, and those REX has only as a "not available" stub"""
import pefile, gzip, sys, re, os
pefile.MAX_SYMBOL_EXPORT_COUNT = 0x10000            # (8192 by default: REXSHIM has more)
R = '/home/claude/wt/media/'; nt = {}; cur = None
for l in gzip.open(R + 'tools/osexp/nt31.gz', 'rt').read().splitlines():
    if l.startswith('['): cur = l.strip('[] ').lower(); nt[cur] = set(); continue
    if cur is None:
        m = re.match(r'(\S+\.\w+):?\s*(.*)', l)
        if m: nt[m[1].lower()] = set(m[2].split())
    else: nt[cur].update(l.split())
def exp(f):
    p = pefile.PE(f, fast_load=True); p.parse_data_directories([0]); r = set()
    for e in getattr(p, 'DIRECTORY_ENTRY_EXPORT', None).symbols if hasattr(p, 'DIRECTORY_ENTRY_EXPORT') else []: r.add(e.name.decode() if e.name else '#%d' % e.ordinal); r.add('#%d' % e.ordinal)
    return r
sh = exp(R + 'bin/x86/REXSHIM.dll') | exp(R + 'bin/x86/REXCORE.dll'); dx = exp(R + 'bin/x86/REXDX.dll'); net = exp(R + 'runtime/net/x86/REXNET.DLL')
bulk = set(re.findall(r'^(\S+)\s+rexb_', open(R + 'src/shim/exports.txt').read(), re.M)); ros = {f.lower(): f for f in os.listdir(R + 'runtime/rosrt')}; seen = {}
for f in sys.argv[1:]:
    p = pefile.PE(f, fast_load=True); p.parse_data_directories([1, 13]); here = {x.lower() for x in os.listdir(os.path.dirname(f) or '.')}
    for attr in ('DIRECTORY_ENTRY_IMPORT', 'DIRECTORY_ENTRY_DELAY_IMPORT'):
        for e in getattr(p, attr, []):
            d = e.dll.decode().lower()
            if d in here: continue
            have = set(nt.get(d, set()) | nt.get(d.rsplit('.', 1)[0], set()))
            if d in ros: have |= seen.setdefault(d, exp(R + 'runtime/rosrt/' + ros[d]))
            if d in ('ws2_32.dll', 'wsock32.dll', 'wininet.dll', 'winhttp.dll', 'crypt32.dll', 'secur32.dll', 'iphlpapi.dll', 'urlmon.dll'): have |= net
            miss = []; st = []
            for i in e.imports:
                n = i.name.decode() if i.name else '#%d' % i.ordinal
                if n in have or n in dx or (n[0] == '#' and d in ('dsound.dll', 'comctl32.dll', 'oleaut32.dll', 'ws2_32.dll', 'wsock32.dll', 'shlwapi.dll')): continue
                if n in sh: (st.append(n) if n in bulk else None); continue
                miss.append(n)
            if miss or st: print(os.path.basename(f), d, 'MISSING', miss, '| STUB', st)
