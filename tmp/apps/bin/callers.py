# callers.py DLL FN... : who calls the exports FN inside DLL (E8 calls)
import pefile,struct,sys,bisect
p=pefile.PE(sys.argv[1]); b=p.OPTIONAL_HEADER.ImageBase; m=p.get_memory_mapped_image()
ex={}
for e in p.DIRECTORY_ENTRY_EXPORT.symbols:
    if e.name: ex.setdefault(b+e.address,e.name.decode())
names=sorted(ex); tg={e.name.decode():b+e.address for e in p.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
def nm(a): i=bisect.bisect_right(names,a)-1; return '%s+%x'%(ex[names[i]],a-names[i])
for f in sys.argv[2:]:
    t=tg.get(f) or (b+int(f,16))
    for i in range(0x1000,len(m)-5):
        if m[i]==0xe8 and b+i+5+struct.unpack_from('<i',m,i+1)[0]==t: print(f,'called at %x'%(b+i),nm(b+i))
