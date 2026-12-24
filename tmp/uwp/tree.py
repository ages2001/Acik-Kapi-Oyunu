# tree.py [PATTERN [N]]: the last tree of the trace (in /tmp/uwp/tree.txt); lines with PATTERN and N lines behind each (at most 60 lines, 150 wide)
import sys,re
L=[]; cnt=0
for l in open('/tmp/uwp/wpfx/drive_c/T/TR.TXT','rb'):
    if b'T|' in l[:80]: L.append(l.split(b'T|',1)[1].decode('latin-1').rstrip()); 
starts=[i for i,l in enumerate(L) if l and not l.startswith('  ')]
if not starts: print('no tree'); sys.exit()
T=[l for l in L[starts[-1]:]]
open('/tmp/uwp/tree.txt','w').write('\n'.join(T)+'\n')
print('layouts',len(starts),'lines',len(T))
if len(sys.argv)>1:
    n=int(sys.argv[2]) if len(sys.argv)>2 else 0; out=0; i=0
    while i<len(T) and out<60:
        if re.search(sys.argv[1],T[i]):
            for k in range(i,min(i+n+1,len(T))):
                print(k,T[k][:150]); out+=1
                if out>=60: break
            i+=n+1
        else: i+=1
