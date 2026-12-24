import pefile,sys,capstone
p=pefile.PE(sys.argv[1]); d=p.get_memory_mapped_image(); b=p.OPTIONAL_HEADER.ImageBase
imp={i.address:i.name.decode() if i.name else '#' for e in p.DIRECTORY_ENTRY_IMPORT for i in e.imports}
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
import re
def s(v):
    o=v-b
    if 0<o<len(d):
        t=d[o:o+60].split(b'\0')[0]
        if len(t)>3 and all(32<=c<127 for c in t): return repr(t.decode())
    return ''
for A in sys.argv[3:]:
    a=int(A,16); n=int(sys.argv[2]); print('==',A)
    # step back to an int3/nop/ret boundary guess: start n*? bytes earlier and resync
    st=a-n*3
    L=list(md.disasm(d[st-b:a-b+90],st))
    for i in L:
        t=[nm for x,nm in imp.items() if hex(x)[2:] in i.op_str]; q=[s(int(x,16)) for x in re.findall(r'0x[0-9a-f]{6}',i.op_str)]
        print('%s%x %s %s %s %s'%('>' if i.address==a else ' ',i.address,i.mnemonic,i.op_str,' '.join(t),' '.join(filter(None,q))))
