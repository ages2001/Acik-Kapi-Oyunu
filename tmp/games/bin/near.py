import pefile,sys,bisect
def tab(f):
    p=pefile.PE(f,fast_load=True); p.parse_data_directories([0])
    return sorted((e.address,(e.name or b'#%d'%e.ordinal).decode()) for e in p.DIRECTORY_ENTRY_EXPORT.symbols)
T={'k':tab('/tmp/games/t/kernel31.dll'),'n':tab('/tmp/games/t/ntdll31.dll'),'u':tab('/tmp/games/t/user31.dll')}
for a in sys.argv[1:]:
    t=T[a[0]]; v=int(a[1:],16); i=bisect.bisect_right([x[0] for x in t],v)-1
    print(a,t[i][1]+'+%x'%(v-t[i][0]))
