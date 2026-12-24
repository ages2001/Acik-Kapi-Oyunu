import pefile,re,sys
p=pefile.PE(sys.argv[1]); L=open(sys.argv[2]).read().splitlines()
m={i.address:(i.name or b'').decode() for d in p.DIRECTORY_ENTRY_IMPORT for i in d.imports}
k=[k for k,l in enumerate(L) if l.strip().startswith(sys.argv[3]+':')][0]
for l in L[k:k+int(sys.argv[4])]:
    q=re.search(r'0x([0-9a-f]{8})',l.split('\t')[-1]) if '\t' in l else None; s=l.split('\t')
    print(s[0].strip(), s[-1], ('<%s>'%m[int(q[1],16)]) if q and int(q[1],16) in m else '')
