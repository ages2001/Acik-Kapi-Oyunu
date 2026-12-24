import pefile,capstone,sys,struct,re
p=pefile.PE(sys.argv[1]); b=p.get_memory_mapped_image(); B=p.OPTIONAL_HEADER.ImageBase; cs=capstone.Cs(3,4); imp={}
for d in p.DIRECTORY_ENTRY_IMPORT:
    for i in d.imports: imp[i.address]=(i.name or b'?').decode()
def show(a,n):
    for i in cs.disasm(b[a:a+n],B+a):
        c=''
        for h in re.findall(r'0x[0-9a-f]+',i.op_str):
            v=int(h,16)
            if v in imp: c+=' ; '+imp[v]
            elif B<=v<B+len(b) and i.mnemonic in('call','jmp') and b[v-B:v-B+2]==b'\xff\x25': c+=' ; ->'+imp.get(struct.unpack('<I',b[v-B+2:v-B+6])[0],'?')
        print('%x %s %s%s'%(i.address-B,i.mnemonic,i.op_str,c))
if sys.argv[2]=='cor':
    r=p.OPTIONAL_HEADER.DATA_DIRECTORY[14].VirtualAddress; h=struct.unpack('<IHHIIII',b[r:r+24]); print('flags %x entry %x'%(h[5],h[6])); show(h[6],0x60)
else: show(int(sys.argv[2],16),int(sys.argv[3],16))
