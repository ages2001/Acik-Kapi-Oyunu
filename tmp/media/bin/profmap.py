#!/usr/bin/env python3
"""profmap.py PROF.TXT MAPFILE [BASE] : the samples by function (input sections of the linker's map)"""
import re, sys, bisect, collections
base = int(sys.argv[3], 16) if len(sys.argv) > 3 else 0x70d00000
sec = []; name = None
for l in open(sys.argv[2], errors='replace'):
    m = re.match(r'^ (\.text\S*)\s*$', l)
    if m: name = m[1]; continue
    m = re.match(r'^ (\.text\S*)?\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)', l)
    if m and int(m[3], 16): sec.append((int(m[2], 16) - base, int(m[3], 16), (m[1] or name or '?').replace('.text$', '').replace('.text.', ''), m[4].split('/')[-1]))
sec.sort(); st = [s[0] for s in sec]; c = collections.Counter(); n = 0
for l in open(sys.argv[1]):
    a = int(l, 16); n += 1; i = bisect.bisect_right(st, a) - 1
    c[(sec[i][2], sec[i][3]) if i >= 0 and sec[i][0] <= a < sec[i][0] + sec[i][1] else ('(elsewhere)', '')] += 1
print(n, 'samples')
for (f, o), k in c.most_common(25): print('%5.1f%%  %s  %s' % (100 * k / n, f, o))
