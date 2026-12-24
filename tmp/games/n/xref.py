import pefile,sys,capstone,struct
p=pefile.PE(sys.argv[1]); s=sys.argv[2].encode(); n=int(sys.argv[3]) if len(sys.argv)>3 else 60
d=p.get_memory_mapped_image(); b=p.OPTIONAL_HEADER.ImageBase
imp={i.address:i.name.decode() if i.name else '#' for e in p.DIRECTORY_ENTRY_IMPORT for i in e.imports}
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
at=-1
while True:
    at=d.find(s+b'\0',at+1)
    if at<0: break
    v=struct.pack('<I',b+at); k=-1
    while True:
        k=d.find(v,k+1)
        if k<0: break
        print('--- string at %x, used at %x'%(b+at,b+k))
        for i in md.disasm(d[k-1:k-1+n*4],b+k-1):
            t=''
            for a,nm in imp.items():
                if hex(a)[2:] in i.op_str: t=nm
            print('%x %s %s %s'%(i.address,i.mnemonic,i.op_str,t))
