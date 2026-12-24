import re,pefile,sys
# rxsym.py DEPLOYED.dll off... : function of our own REXSHIM (map of the newest build, matched by bytes)
B=None; T=[]
for l in open('/home/claude/RetroExtender/build/obj/REXSHIM.map',errors='replace'):
    m=re.match(r'^([0-9a-f]{8})[*+s ]*\s+(\S+)',l)
    if m and 0x3C000000<=int(m[1],16)<0x3C400000: T.append((int(m[1],16)-0x3C000000,m[2]))
T.sort()
nb=pefile.PE('/home/claude/RetroExtender/bin/x86/REXSHIM.dll').get_memory_mapped_image(); ob=pefile.PE(sys.argv[1]).get_memory_mapped_image()
for a in sys.argv[2:]:
    x=int(a,16); pat=ob[x-16:x+8]; best=None
    for d in sorted(range(-0x1000,0x1000),key=abs):
        if sum(1 for i in range(24) if nb[x-16+d+i]==pat[i])>=19: best=d; break
    y=x+(best or 0); c=[t for t in T if t[0]<=y]; print(a,'delta',best,c[-1][1] if c else '?','+%x'%(y-c[-1][0]) if c else '')
