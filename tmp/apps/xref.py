# xref.py FILE RVA... : call/jmp rel32 and absolute references to an address
import pefile,re,struct,sys
pe=pefile.PE(sys.argv[1],fast_load=True); ib=pe.OPTIONAL_HEADER.ImageBase
for a in sys.argv[2:]:
    a=int(a,16); out=[]
    for s in pe.sections:
        t=pe.get_data(s.VirtualAddress,s.SizeOfRawData); b=s.VirtualAddress
        if s.Characteristics & 0x20000000:
            for m in re.finditer(rb'[\xe8\xe9]',t):
                i=m.start()
                if i+5<=len(t) and b+i+5+struct.unpack('<i',t[i+1:i+5])[0]==a: out.append(('call ' if t[i]==0xe8 else 'jmp ')+hex(b+i))
        for m in re.finditer(re.escape(struct.pack('<I',ib+a)),t): out.append('abs '+hex(b+m.start()))
    print(hex(a),out)
