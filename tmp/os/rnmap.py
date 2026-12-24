# rnmap.py HEX... : REXNET offsets -> function (section names of the map file)
import re,sys
L=open('/home/claude/dl/osn/build/x86/REXNET.MAP',errors='replace').read().split('\n'); S=[]
for i,l in enumerate(L):
    m=re.match(r'\s*(\.\w+\S*)?\s*0x([0-9a-f]{8,16})\s+0x([0-9a-f]+)\s+(\S+)$',l)
    if m and int(m.group(3),16): S.append((int(m.group(2),16),int(m.group(3),16),m.group(1) or L[i-1].strip(),m.group(4).split('/')[-1]))
for a in sys.argv[1:]:
    v=0x5A000000+int(a,16)
    for s in S:
        if s[0]<=v<s[0]+s[1]: print(a,s[2],s[3],hex(v-s[0]))
