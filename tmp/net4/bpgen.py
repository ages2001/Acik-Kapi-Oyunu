import pefile,re,struct,capstone,bisect,pickle
dll,pdb='/tmp/net4/x/clr.dll','/tmp/net4/clr.pdb'
pe=pefile.PE(dll); b=pe.get_memory_mapped_image(); B=pe.OPTIONAL_HEADER.ImageBase
cs=capstone.Cs(3,4)
out=[]
for m in re.finditer(re.escape(struct.pack('<I',0x8007007A)),b):
    p=m.start()
    for back in range(1,8):
        ok=False
        for i in cs.disasm(b[p-back:p-back+16],B+p-back):
            if i.size>=back+4 and '0x8007007a' in i.op_str and i.address+i.size==B+p+4: ok=i
            break
        if ok: break
    if ok and not ok.mnemonic.startswith('cmp'): out.append(ok.address)
open('/tmp/net4/bps.txt','w').write('\n'.join('%x'%x for x in out)); print(len(out))
