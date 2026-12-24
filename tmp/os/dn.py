import sys,struct
from capstone import *
sys.path.insert(0,'/tmp/os'); import impall
FN=sys.argv[1]; BASE=int(sys.argv[2],16)
d=open(FN,'rb').read(); a,b=int(sys.argv[3],16),int(sys.argv[4],16)
pe,=struct.unpack_from('<I',d,0x3c); n,=struct.unpack_from('<H',d,pe+6); so,=struct.unpack_from('<H',d,pe+20); opt=pe+24
sec=[struct.unpack_from('<8sIIII',d,opt+so+40*i) for i in range(n)]
def off(r):
    for nm,vs,va,rs,ro in sec:
        if va<=r<va+max(vs,rs): return r-va+ro
imp={}
for k,v in impall.imports(FN).items():
    for nm,i in v: imp[BASE+i]=k+'!'+nm
md=Cs(CS_ARCH_X86,CS_MODE_32)
if len(sys.argv)>5: print(d[off(a-BASE):off(a-BASE)+b-a]); sys.exit()
for i in md.disasm(d[off(a-BASE):off(a-BASE)+b-a],a):
    s='%08x  %-7s %s'%(i.address,i.mnemonic,i.op_str)
    for t in imp:
        if '0x%x'%t in i.op_str: s+='   ; '+imp[t]
    print(s)
