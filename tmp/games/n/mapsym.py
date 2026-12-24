# mapsym.py MAP BASE RVA... : the function (a -ffunction-sections section) an offset lies in
import re, sys
b = int(sys.argv[2], 16); S = []; sec = None
for l in open(sys.argv[1], errors='replace'):
    m = re.match(r' (\.text\S*)?\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)', l)
    if m:
        if m[1]: sec = m[1]
        S.append((int(m[2], 16), int(m[3], 16), sec, m[4].split('/')[-1])); continue
    m = re.match(r' (\.text\S*)$', l)
    if m: sec = m[1]
for a in sys.argv[3:]:
    v = b + int(a, 16)
    r = [s for s in S if s[0] <= v < s[0] + s[1] and '.o' in s[3]]
    print(a, *['%s+%x (%s)' % (s[2], v - s[0], s[3]) for s in r[:2]])
