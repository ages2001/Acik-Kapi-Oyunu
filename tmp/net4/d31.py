import pefile,capstone,sys,re
q=pefile.PE(sys.argv[1]); b=q.get_memory_mapped_image(); cs=capstone.Cs(3,4); B=q.OPTIONAL_HEADER.ImageBase; imp={}
for d in getattr(q,'DIRECTORY_ENTRY_IMPORT',[]):
    for i in d.imports: imp[i.address]=(i.name or b'#%d'%i.ordinal).decode()
a,n=int(sys.argv[2],16),int(sys.argv[3],16)
for i in cs.disasm(b[a:a+n],B+a):
    c=''
    for h in re.findall(r'0x[0-9a-f]+',i.op_str):
        if int(h,16) in imp: c=' ; '+imp[int(h,16)]
    print('%x %s %s%s'%(i.address-B,i.mnemonic,i.op_str,c))
