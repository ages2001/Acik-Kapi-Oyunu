# sym.py OFF... : REXSHIM.DLL+OFF -> function
import re,sys,bisect
s=[]
for l in open('/home/claude/wt/apps/build/obj/REXSHIM.map',encoding='latin1'):
    g=re.match(r'^(3c[0-9a-f]{6})[+*s]*\s+(\S+)',l)
    if g: s.append((int(g[1],16)-0x3c000000,g[2]))
s.sort()
for x in sys.argv[1:]:
    v=int(x,16); i=bisect.bisect_right(s,(v,'~'))-1; print(x,s[i][1],hex(v-s[i][0]))
