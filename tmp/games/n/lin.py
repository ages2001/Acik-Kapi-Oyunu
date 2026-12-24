import pefile,sys,capstone
p=pefile.PE(sys.argv[1]); d=p.get_memory_mapped_image(); b=p.OPTIONAL_HEADER.ImageBase; a=int(sys.argv[2],16); n=int(sys.argv[3])
for k,i in enumerate(capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32).disasm(d[a-b:a-b+n*8],a)):
    if k>=n: break
    print('%x %s %s'%(i.address,i.mnemonic,i.op_str))
