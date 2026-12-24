# slot.py FILE SLOTVA... : code that calls / loads through a slot
import pefile,struct,sys
p=pefile.PE(sys.argv[1],fast_load=True); base=p.OPTIONAL_HEADER.ImageBase
s0=p.sections[0]; b=s0.get_data(); va=base+s0.VirtualAddress
for a in sys.argv[2:]:
    v=struct.pack('<I',int(a,16)); i=b.find(v); r=[]
    while i>=0: r.append((hex(va+i-2),b[i-2:i].hex())); i=b.find(v,i+1)
    print(a,len(r),r[:60])
