# xr.py FILE RVA...: who calls it (E8/E9) or holds its address
import pefile,sys,struct
p=pefile.PE(sys.argv[1],fast_load=True); b=p.OPTIONAL_HEADER.ImageBase; m=p.get_memory_mapped_image()
t=p.sections[0]; lo,hi=t.VirtualAddress,t.VirtualAddress+t.Misc_VirtualSize
for a in sys.argv[2:]:
    r=int(a,16); out=[]
    for i in range(lo,hi-5):
        if m[i] in(0xe8,0xe9) and (i+5+struct.unpack_from('<i',m,i+1)[0])==r: out.append(hex(i))
    k=struct.pack('<I',b+r); i=m.find(k)
    while i>=0: out.append('ref '+hex(i)); i=m.find(k,i+1)
    print(a,out[:30])
