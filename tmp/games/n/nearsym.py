# nearsym.py DLL RVAhex... : nearest export below each address (Itanium names demangled)
import sys,subprocess,pefile
p=pefile.PE(sys.argv[1],fast_load=True); p.parse_data_directories([0])
e=sorted((s.address,(s.name or b'?').decode()) for s in p.DIRECTORY_ENTRY_EXPORT.symbols)
import bisect
k=[a for a,_ in e]
for r in sys.argv[2:]:
    v=int(r,16); i=bisect.bisect_right(k,v)-1; n=e[i][1]; d=subprocess.run(['c++filt',n],capture_output=True,text=True).stdout.strip()
    print(r,d[:110],'+%x'%(v-k[i]))
