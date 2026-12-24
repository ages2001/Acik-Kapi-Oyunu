#!/usr/bin/env python3
"""mods.py [NAME]: modules (base size name) of the process whose module list has NAME (default MMFS2)"""
import sys, re, time
sys.argv = [sys.argv[0], '0'] + sys.argv[1:]
src = open('/tmp/games/bin/prof.py').read().split("n = int(sys.argv[1])")[0]; exec(src)
want = (sys.argv[2] if len(sys.argv) > 2 else 'MMFS2').upper()
seen = set()
for i in range(400):
    cmd('cont'); time.sleep(0.01); cmd('stop'); e, cr3, fs, cpl, esp, hlt = regs()
    if cpl != 3 or cr3 in seen: continue
    m = mods(fs)
    if not m: continue
    seen.add(cr3)
    if any(want in x[2].upper() for x in m):
        print('CR3 %x' % cr3)
        for b, s, nm in sorted(m): print('%08x %06x %s' % (b, s, nm))
        break
else: print('not seen', [hex(c) for c in seen])
