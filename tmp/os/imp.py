import re,pefile,sys
pe=pefile.PE(sys.argv[1],fast_load=True); pe.parse_data_directories([1])
A={i.address:(i.name.decode() if i.name else d.dll.decode()+'#%d'%i.ordinal) for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports}
for l in open(sys.argv[2]):
    q=re.search(r'ds:0x([0-9a-f]+)',l)
    if q and int(q.group(1),16) in A: l=l.rstrip()+'   ; '+A[int(q.group(1),16)]+'\n'
    sys.stdout.write(l)
