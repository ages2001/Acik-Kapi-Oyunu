# uni.py DLL RVA... - the function of REXUNI / REXCORE / REXSHIM / REXDX an address lies in (build/obj/*.map of the last build)
import re,sys
name=sys.argv[1].upper(); base={'REXUNI':0x3C500000,'REXCORE':0x3C400000,'REXSHIM':0x3C000000,'REXDX':0x3C600000}[name]
syms=sorted((int(m.group(1),16),m.group(2)) for m in re.finditer(r'^([0-9a-f]{8})[*+ ]\s+(\S+)$',open('/home/claude/wt/os/build/obj/%s.map'%name).read(),re.M))
for a in sys.argv[2:]:
    v=base+int(a,16); best=None
    for o,n in syms:
        if o<=v: best=(o,n)
        else: break
    print('%s+%s'%(name,a), '%s+%x'%(best[1],v-best[0]) if best else None)
