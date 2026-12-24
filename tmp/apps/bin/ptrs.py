# ptrs.py FILE VA... : where a wrapper's address stands (tables), and the code that calls or jumps through that slot
import pefile,struct,sys
p=pefile.PE(sys.argv[1],fast_load=True); base=p.OPTIONAL_HEADER.ImageBase
secs=[(base+s.VirtualAddress,s.get_data()) for s in p.sections]
def find(pat):
    r=[]
    for va,b in secs:
        i=b.find(pat)
        while i>=0: r.append(va+i); i=b.find(pat,i+1)
    return r
for a in sys.argv[2:]:
    a=int(a,16)
    for s in find(struct.pack('<I',a)):
        print(hex(a),'at',hex(s))
        for op,n in ((b'\xff\x15','call'),(b'\xff\x25','jmp'),(b'\xa1','mov eax'),(b'\x8b\x35','mov esi'),(b'\x8b\x3d','mov edi'),(b'\x8b\x1d','mov ebx')):
            q=find(op+struct.pack('<I',s))
            if q: print('   ',n,[hex(x) for x in q[:40]])
