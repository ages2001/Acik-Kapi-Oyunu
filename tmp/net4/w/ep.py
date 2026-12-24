import pefile,capstone,sys,struct
for f in sys.argv[1:]:
    p=pefile.PE(f); b=p.OPTIONAL_HEADER.ImageBase; e=p.OPTIONAL_HEADER.AddressOfEntryPoint
    md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
    imp={i2.address:(i.dll.decode()+'!'+(i2.name or b'#').decode()) for i in p.DIRECTORY_ENTRY_IMPORT for i2 in i.imports}
    print(f,[ (s.Name.strip(b'\0').decode(),hex(s.VirtualAddress),hex(s.Misc_VirtualSize)) for s in p.sections])
    d=p.get_data(e,0x60)
    for x in md.disasm(d,b+e):
        n=''
        for k,v in imp.items():
            if hex(k) in x.op_str: n=v
        print('%x %s %s %s'%(x.address,x.mnemonic,x.op_str,n))
        if x.mnemonic=='ret': break
    c=p.OPTIONAL_HEADER.DATA_DIRECTORY[14]
    h=p.get_data(c.VirtualAddress,72); print('cor',[hex(v) for v in struct.unpack('<18I',h)])
