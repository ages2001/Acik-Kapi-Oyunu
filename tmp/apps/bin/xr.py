# xr.py FILE NAME|0xVA ... : who calls an import (through its slot) or refers to an address / a string
import pefile,struct,sys,re
p=pefile.PE(sys.argv[1]); m=p.get_memory_mapped_image(); B=p.OPTIONAL_HEADER.ImageBase
sl={}
for k in ('DIRECTORY_ENTRY_IMPORT','DIRECTORY_ENTRY_DELAY_IMPORT'):
    for e in getattr(p,k,[]):
        for i in e.imports:
            if i.name: sl.setdefault(i.name.decode(),[]).append((i.address,e.dll.decode()))
def refs(v): return [B+x.start() for x in re.finditer(re.escape(struct.pack('<I',v)),m)]
def calls(v):
    r=[]
    for x in re.finditer(b'[\xe8\xe9]',m):
        o=x.start()
        if o+5<=len(m) and (o+5+struct.unpack_from('<i',m,o+1)[0])==v-B: r.append(B+o)
    return r
for n in sys.argv[2:]:
    if n.startswith('0x'):
        v=int(n,16); print(n,'refs',[hex(x) for x in refs(v)][:20],'calls',[hex(x) for x in calls(v)][:30])
    elif n in sl:
        for a,d in sl[n]: print(n,d,hex(a),[hex(x) for x in refs(a)][:30])
    else:
        for enc in ('ascii','utf-16le'):
            for x in re.finditer(re.escape(n.encode(enc)),m): print('string',enc,hex(B+x.start()),[hex(y) for y in refs(B+x.start())][:10])
