#!/usr/bin/env python3
"""sym.py MODULE+OFF ... : nearest export names (NT 3.1 system DLLs, REXSHIM, REXCORE, ReactOS DLLs as shipped; ReactOS ones prepared by REX keep their offsets)"""
import sys, pefile, bisect, os, re
R = '/home/claude/wt/office/'; C = {}
def load(m):
    k = m.lower(); b = os.path.splitext(k)[0]
    if b.startswith('rx') and len(b) > 3: b = {'rxrpcrt4': 'rpcrt4', 'rxcomctl': 'comctl32'}.get(b, b[2:])
    for p in (R + 'bin/x86/' + {'rexshim': 'REXSHIM.dll', 'rexcore': 'REXCORE.dll'}.get(b, '?'), '/tmp/office/nt31/' + b.upper() + '.DLL' if not k.startswith('rx') else '?', R + 'runtime/rosrt/' + b + '.dll', '/tmp/office/o12/Setup/Enterprise.WW/' + b + '.dll'):
        if os.path.exists(p):
            q = pefile.PE(p, fast_load=True); q.parse_data_directories([0]); e = sorted((s.address, (s.name or b'#%d' % s.ordinal).decode()) for s in q.DIRECTORY_ENTRY_EXPORT.symbols) if hasattr(q, 'DIRECTORY_ENTRY_EXPORT') else []
            return e
    return []
for a in sys.argv[1:]:
    m = re.match(r'(.+?)\+([0-9a-fA-F]+)$', a)
    if not m: print(a); continue
    if m[1] not in C: C[m[1]] = load(m[1])
    e = C[m[1]]; o = int(m[2], 16); i = bisect.bisect(e, (o, '~')) - 1
    print('%-28s %s' % (a, '%s+%x' % (e[i][1], o - e[i][0]) if i >= 0 else '?'))
