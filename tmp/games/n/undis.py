import pefile,sys,capstone
p=pefile.PE(sys.argv[1]); d=p.get_memory_mapped_image(); b=p.OPTIONAL_HEADER.ImageBase
imp={i.address:i.name.decode() if i.name else '#' for e in p.DIRECTORY_ENTRY_IMPORT for i in e.imports}
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32); a=int(sys.argv[2],16)
for n,i in enumerate(md.disasm(d[a-b:a-b+4000],a)):
    if n>=int(sys.argv[3]): break
    print('%x %s %s %s'%(i.address,i.mnemonic,i.op_str,' '.join(nm for x,nm in imp.items() if hex(x)[2:] in i.op_str)))
