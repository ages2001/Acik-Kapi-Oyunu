# ws.py EXE NAME... : the code before each use of an import (for a look at its arguments)
import pefile,re,struct,subprocess,sys
p=pefile.PE(sys.argv[1]); b=p.OPTIONAL_HEADER.ImageBase; N=int(__import__('os').environ.get('N','60'))
imp={}
for d in p.DIRECTORY_ENTRY_IMPORT:
    for i in d.imports:
        if i.name: imp.setdefault(i.name.decode(),[]).append(i.address)
for s in p.sections:
    if not s.Characteristics&0x20000000: continue
    c=s.get_data(); va=s.VirtualAddress+b
    for n in sys.argv[2:]:
        for a in imp.get(n,[]):
            th=[va+m.start() for m in re.finditer(re.escape(b'\xff\x25'+struct.pack('<I',a)),c)]
            use=[va+m.start() for m in re.finditer(re.escape(b'\xff\x15'+struct.pack('<I',a)),c)]
            for t in th: use+=[va+m.start() for m in re.finditer(b'\xe8',c) if m.start()+5<=len(c) and (va+m.start()+5+struct.unpack('<i',c[m.start()+1:m.start()+5])[0])&0xffffffff==t]
            for u in use:
                o=u-va; q=c[max(0,o-N):o+12]; open('/tmp/apps/x.bin','wb').write(q)
                print('==',n,hex(u)); print(subprocess.run(['ndisasm','-b32','-o',hex(u-min(o,N)),'/tmp/apps/x.bin'],capture_output=True,text=True).stdout)
