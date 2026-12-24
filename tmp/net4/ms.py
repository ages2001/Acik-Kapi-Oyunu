import pefile,capstone,struct,re,sys
p=pefile.PE('/tmp/net4/vcs/MSENV.DLL'); b=p.get_memory_mapped_image(); B=p.OPTIONAL_HEADER.ImageBase; cs=capstone.Cs(3,4)
imp={}
for d in p.DIRECTORY_ENTRY_IMPORT:
    for i in d.imports: imp[i.address]=(i.name or b'#%d'%i.ordinal).decode()
# prepared file: the original slots are in the old import table: names by the old thunks are gone; read .rex map: use slots' names from original in _REX
try:
    q=pefile.PE('/tmp/net4/vcs/MSENVO.DLL')
    for d in q.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports: imp[i.address]=(i.name or b'#%d'%i.ordinal).decode()
except Exception as e: print(e)
a,n=int(sys.argv[1],16),int(sys.argv[2],16)
for i in cs.disasm(b[a:a+n],B+a):
    c=''
    for h in re.findall(r'0x[0-9a-f]+',i.op_str):
        if int(h,16) in imp: c=' ; '+imp[int(h,16)]
    print('%x %s %s%s'%(i.address-B,i.mnemonic,i.op_str,c))
