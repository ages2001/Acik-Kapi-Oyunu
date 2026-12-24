"""strref.py FILE TEXT [BEFORE] [AFTER]: code around the places that use a string, with names of imports and strings"""
import pefile,capstone,sys,re
f=sys.argv[1]; B=int(sys.argv[3]) if len(sys.argv)>3 else 260; A=int(sys.argv[4]) if len(sys.argv)>4 else 40
p=pefile.PE(f); d=p.get_memory_mapped_image(); b=p.OPTIONAL_HEADER.ImageBase; end=b+len(d)
imp={}
for e in getattr(p,'DIRECTORY_ENTRY_IMPORT',[]):
    for i in e.imports: imp[i.address]=(i.name or b'?').decode()
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
def show(j):
    print('ref',hex(b+j))
    for x in list(md.disasm(d[j-B:j+A],b+j-B)):
        o=x.op_str
        for w in re.findall(r'0x[0-9a-f]{5,8}',x.op_str):
            a=int(w,16)
            if a in imp: o+='   ; '+imp[a]
            elif b<a<end:
                q=d[a-b:a-b+120]
                if len(q)>4 and 32<=q[0]<127 and q[1]==0 and 32<=q[2]<127: o+='   L"%s"'%q.decode('utf-16le','replace').split('\0')[0]
                elif len(q)>4 and all(32<=c<127 for c in q[:4]): o+='   "%s"'%q.split(b'\0')[0].decode('latin1')
        print(hex(x.address),x.mnemonic,o)
if sys.argv[2].startswith('0x'): show(int(sys.argv[2],16)-b); sys.exit()
for e in ('utf-16le','latin1'):
    s=sys.argv[2].encode(e); k=d.find(s)
    while k>=0:
        t=(b+k).to_bytes(4,'little'); j=d.find(t)
        while j>=0: show(j); j=d.find(t,j+1)
        k=d.find(s,k+1)
