import pefile,sys,re,struct
p=pefile.PE(sys.argv[1],fast_load=True); s=[x for x in p.sections if x.Name.startswith(b'.text')][0]; d=s.get_data(); va=p.OPTIONAL_HEADER.ImageBase+s.VirtualAddress
for m in re.finditer(rb'(\x68|\xC7\x04\x24|\xC7\x44\x24\x04|\xC7\x44\x24.)(.[\x00-\x0F]\x04\x00)',d,re.S):
    n=struct.unpack('<I',m[2])[0]
    if 0x40000<=n<0x41000: print(hex(n),hex(va+m.start()),m[0].hex())
