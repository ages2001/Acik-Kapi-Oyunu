import sys,pefile,capstone
p=pefile.PE(sys.argv[1]); names=sys.argv[2].split(','); N=int(sys.argv[3]) if len(sys.argv)>3 else 14
b=p.OPTIONAL_HEADER.ImageBase; d=p.get_memory_mapped_image()
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
for e in p.DIRECTORY_ENTRY_IMPORT:
    for i in e.imports:
        n=(i.name or b'').decode()
        if n in names:
            t=i.address.to_bytes(4,'little'); k=0
            while 1:
                k=d.find(t,k)
                if k<0: break
                print('==',n,hex(b+k-2)); 
                for x in list(md.disasm(d[k-2:k+60],b+k-2))[:N]: print('   %x %s %s'%(x.address,x.mnemonic,x.op_str))
                k+=1
