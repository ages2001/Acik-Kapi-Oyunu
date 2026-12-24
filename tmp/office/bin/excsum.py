#!/usr/bin/env python3
"""excsum.py [FILE] [MAXEVENTS] [CHAINLEN] : ntg.out with repeated events folded and chains cut"""
import sys, re
f = sys.argv[1] if len(sys.argv) > 1 else '/home/claude/vm/office/ntg.out'; mx = int(sys.argv[2]) if len(sys.argv) > 2 else 25; cl = int(sys.argv[3]) if len(sys.argv) > 3 else 28
L = open(f, errors='replace').read().split('\n'); ev = []; cur = None
for l in L:
    if l.startswith('['): cur = [l]; ev.append(cur)
    elif cur is not None and l.strip(): cur.append(l)
    elif l.strip(): ev.append([l])
last = None; n = 0; shown = 0
def key(e): return re.sub(r'info .*', '', e[0])
i = 0
while i < len(ev) and shown < mx:
    j = i
    while j + 1 < len(ev) and key(ev[j + 1]) == key(ev[i]): j += 1
    e = ev[i]; shown += 1
    print(e[0] + ('   (x%d)' % (j - i + 1) if j > i else ''))
    for l in e[1:]:
        if l.strip().startswith('chain'): w = l.split(); print('   chain ' + ' '.join(w[1:cl + 1]))
        elif l.strip().startswith('modules'): print('   ' + l.strip()[:1500])
        else: print('  ' + l[:300])
    i = j + 1
print('(%d events)' % len(ev))
