import pefile,subprocess,sys
f,start,end=sys.argv[1],int(sys.argv[2],16),int(sys.argv[3],16)
p=pefile.PE(f,fast_load=True); b=p.OPTIONAL_HEADER.ImageBase
p.parse_data_directories([1,13])
imp={}
for d in getattr(p,'DIRECTORY_ENTRY_IMPORT',[])+getattr(p,'DIRECTORY_ENTRY_DELAY_IMPORT',[]):
    for i in d.imports: imp[i.address]=(i.name or b'#%d'%(i.ordinal or 0)).decode()
open('/tmp/apps/x.bin','wb').write(p.get_data(start,end-start))
o=subprocess.run(['ndisasm','-b32','-o',hex(b+start),'/tmp/apps/x.bin'],capture_output=True,text=True).stdout
import re
for l in o.splitlines():
    m=re.search(r'\[(?:dword )?0x([0-9a-f]+)\]',l)
    if m and int(m.group(1),16) in imp: l+='   ; '+imp[int(m.group(1),16)]
    try: a=int(l[:8],16)-b; print('%05x'%a,l[10:])
    except ValueError: print(l)
