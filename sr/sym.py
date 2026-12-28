# sym.py MAP offset... : nearest symbol below module offset (Open Watcom map, image base from _TEXT & ~0xffff)
import sys,re
sy=[]; base=None
for l in open(sys.argv[1],errors='replace'):
    m=re.match(r'^_TEXT\s+CODE\s+\S+\s+([0-9a-f]{8})',l)
    if m: base=int(m[1],16)&~0xffff
    m=re.match(r'^([0-9a-f]{8})[*+s]?\s+(\S+)\s*$',l)
    if m: sy.append((int(m[1],16),m[2]))
sy.sort()
for a in sys.argv[2:]:
    o=base+int(a,16); x=[s for s in sy if s[0]<=o][-1]; print(a,'%s+%x'%(x[1],o-x[0]))
