# dis.py FILE RVA LEN [BASE]: disassembly, names of data addresses that are IIDs or strings
import pefile,capstone,sys,struct,uuid
p=pefile.PE(sys.argv[1],fast_load=True); r=int(sys.argv[2],16); n=int(sys.argv[3],16); b=p.OPTIONAL_HEADER.ImageBase
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32); md.skipdata=True
import re
for i in md.disasm(p.get_data(r,n),b+r):
    x=''
    for h in re.findall(r'0x[0-9a-f]{6,8}',i.op_str):
        a=int(h,16)-b
        if 0<a<p.OPTIONAL_HEADER.SizeOfImage and i.mnemonic in('push','mov','cmp','lea'):
            d=p.get_data(a,40)
            try:
                s=d.decode('utf-16le','ignore').split('\0')[0]
                if len(s)>3 and s.isascii() and s.isprintable(): x+=' "'+s+'"'
                elif d[7]>>4 in(4,5) and d[8]>>6==2: x+=' {'+str(uuid.UUID(bytes_le=d[:16])).upper()+'}'
            except Exception: pass
    print('%x'%i.address,i.mnemonic,i.op_str,x)
