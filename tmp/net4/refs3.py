import re,struct,sys,pickle,bisect,pefile
pe=pefile.PE(sys.argv[1]); b=open(sys.argv[1],'rb').read()
t=[s for s in pe.sections if s.Name.startswith(b'.text')][0]
code=b[t.PointerToRawData:t.PointerToRawData+t.SizeOfRawData]
syms=pickle.load(open(sys.argv[2],'rb'))

L=sorted(syms[0])
def near(r):
    i=bisect.bisect(L,(r,'~'))-1; return '%s+%x'%(L[i][1],r-L[i][0])
for e in pe.DIRECTORY_ENTRY_IMPORT:
    for i in e.imports:
        n=(i.name or b'').decode()
        if re.match(r'LoadImage|LoadBitmap|CreateDIB|BitBlt|StretchBlt|GdipLoad|OleLoadPicture|DrawIcon',n):
            for m in re.finditer(re.escape(struct.pack('<I',i.address)),code): print(n,near(t.VirtualAddress+m.start()))
for v in (0x46f,0x478,0x46b,0x477,0xc):
    for m in re.finditer(re.escape(b'\x68'+struct.pack('<I',v)),code): print('push',hex(v),near(t.VirtualAddress+m.start()))
