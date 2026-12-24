# sref.py DLL PDB STRING... : functions that use a wide string
import pefile,re,struct,subprocess,sys
dll,pdb=sys.argv[1:3]
pe=pefile.PE(dll); b=pe.get_memory_mapped_image(); B=pe.OPTIONAL_HEADER.ImageBase
o=[]
for s in sys.argv[3:]:
    for m in re.finditer(re.escape(s.encode('utf-16le')),b):
        for x in re.finditer(re.escape(struct.pack('<I',B+m.start())),b): o.append('%s M+%x raw %x'%(s,x.start(),x.start()))
print(subprocess.run(['python3','/home/claude/sr/sym.py',dll,pdb,'M'],input='\n'.join(o)+'\n',capture_output=True,text=True).stdout)
