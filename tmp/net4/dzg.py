# dzg.py DLL PDB RVA LEN : disassembly with imports and symbols
import pefile,capstone,sys,subprocess,re
dll,pdb,a,n=sys.argv[1],sys.argv[2],int(sys.argv[3],16),int(sys.argv[4],16)
pe=pefile.PE(dll); B=pe.OPTIONAL_HEADER.ImageBase; b=pe.get_memory_mapped_image(); cs=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
imp={}
for k in ('DIRECTORY_ENTRY_IMPORT','DIRECTORY_ENTRY_DELAY_IMPORT'):
    for d in getattr(pe,k,[]):
        for i in d.imports: imp[i.address]=(i.name or b'#%d'%i.ordinal).decode()
out=[]
for i in cs.disasm(b[a:a+n],B+a):
    c=''
    for h in re.findall(r'0x[0-9a-f]+',i.op_str):
        v=int(h,16)
        if v in imp: c+=' ; '+imp[v]
        elif B<=v<B+len(b): c+=' ; M+%x'%(v-B)
    out.append('%x %s %s%s'%(i.address-B,i.mnemonic,i.op_str,c))
r=subprocess.run(['python3','/home/claude/sr/sym.py',dll,pdb,'M'],input='\n'.join(out)+'\n',capture_output=True,text=True).stdout; print(r)
