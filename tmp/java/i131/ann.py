import pefile,re,sys
p=pefile.PE(sys.argv[1]); L=open(sys.argv[2]).read().splitlines()
m={i.address:(i.name or b'#%d'%(i.ordinal or 0)).decode() for d in p.DIRECTORY_ENTRY_IMPORT for i in d.imports}
def show(a,b):
    for l in L[a:b]:
        q=re.search(r'\*?0x([0-9a-f]{7,8})',l.split('\t')[-1]) if '\t' in l else None; s=l.split('\t')
        print(s[0].strip(), s[-1], ('<%s>'%m[int(q[1],16)]) if q and int(q[1],16) in m else '')
if sys.argv[3]=='imp':
    a=[k for k,v in m.items() if v==sys.argv[4]][0]; ix=[k for k,l in enumerate(L) if '0x%x'%a in l]
    print([L[k].split(':')[0].strip() for k in ix])
    for k in ix[:1]: show(k-int(sys.argv[5]),k+int(sys.argv[6]))
else:
    k=[k for k,l in enumerate(L) if l.strip().startswith(sys.argv[3]+':')][0]; show(k-int(sys.argv[4]),k+int(sys.argv[5]))
