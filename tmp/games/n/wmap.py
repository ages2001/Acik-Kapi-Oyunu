# wmap.py MAP RVA... : nearest symbol of a Watcom linker map with flat addresses
import re,sys,bisect
S=[]
for l in open(sys.argv[1],errors='replace'):
    m=re.match(r'^([0-9a-f]{8})[+* s]*\s+(\S.*)$',l)
    if m and int(m[1],16)>=0x3c000000: S.append((int(m[1],16),m[2]))
S.sort(); K=[s[0] for s in S]; b=K[0]&~0xFFFF
for a in sys.argv[2:]:
    v=int(a,16)+b; i=bisect.bisect_right(K,v)-1; print(a, S[i][1], '+%x'%(v-K[i]))
