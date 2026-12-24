"""xref.py FILE ADDR.. : places in the code that hold this address"""
import pefile,sys,struct
from capstone import *
p=pefile.PE(sys.argv[1],fast_load=True); b=p.OPTIONAL_HEADER.ImageBase; img=p.get_memory_mapped_image(); m=Cs(CS_ARCH_X86,CS_MODE_32)
for a in sys.argv[2:]:
    k=struct.pack('<I',int(a,16)); i=0; print('==',a)
    while True:
        i=img.find(k,i)
        if i<0: break
        t='?'
        for back in range(1,8):
            r=list(m.disasm(img[i-back:i+12],b+i-back,1))
            if r and r[0].size>=back+4 and hex(int(a,16)) in r[0].op_str: t='%x %s %s'%(r[0].address,r[0].mnemonic,r[0].op_str)
        print('  ',t if t!='?' else hex(b+i)+' data'); i+=4
def calls(t):
    r=[]
    for i in range(0x1000,len(img)-5):
        if img[i]==0xE8 and (b+i+5+struct.unpack_from('<i',img,i+1)[0])&0xffffffff==t: r.append(b+i)
    return r
