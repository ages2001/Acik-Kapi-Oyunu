"""kth.py PID : for each thread of the process (memory copy of frz.py): the kernel stack from its saved pointer up, with kernel names"""
import re,sys,struct,io,contextlib,bisect,pefile
pid=sys.argv[1]; sys.argv=['frz.py',pid,'old']; src=open('/tmp/games/bin/frz.py').read()
with contextlib.redirect_stdout(io.StringIO()): exec(src)
p=pefile.PE('/tmp/games/t/krnl31.exe',fast_load=True); p.parse_data_directories([0]); kb=p.OPTIONAL_HEADER.ImageBase; kz=p.OPTIONAL_HEADER.SizeOfImage
T=sorted((kb+e.address,(e.name or b'#').decode()) for e in p.DIRECTORY_ENTRY_EXPORT.symbols); A=[x[0] for x in T]
def nm(v):
    i=bisect.bisect_right(A,v)-1; return '%s+%x'%(T[i][1],v-A[i]) if i>=0 else '?'
cand={}
for v,i in sorted(teb,reverse=True):
    for k in np.nonzero(m==v)[0]:
        k=int(k); ini,cur=int(m[k-2]),int(m[k-1]); prc=int(m[k-12])
        if ini&0xFFF or not (0xF0000000<=cur<ini<0xFFC00000) or ini-cur>0x2000: continue
        cand.setdefault(prc,[]).append((v,int(P[i,9]),k*4,ini,cur))
# our process: the one whose thread's stack holds a trap frame with the user stack of this TEB
best=None
for prc,l in cand.items():
    ok=0
    for v,tid,pa,ini,cur in l:
        i=dict((a,b) for a,b in teb)[v]; base,lim=int(P[i,1]),int(P[i,2]); q=phys(ini-0x94+0xC)
        if q and lim<=int(m[q//4])<base: ok+=1
    if best is None or ok>best[0]: best=(ok,prc)
print('process object %x, %d threads with a live kernel stack'%(best[1],best[0]))
for v,tid,pa,ini,cur in sorted(cand[best[1]],key=lambda x:-x[0]):
    st=[int(x) for x in m[pa//4-24:pa//4+40]]
    print('thread %x: KTHREAD.Teb at %x, kernel stack %x..%x'%(tid,pa,cur,ini)); b=mem(cur,ini-cur) or b''
    if not b: print('   (stack not in memory)'); continue
    for k in range(0,len(b)-3,4):
        a,=struct.unpack_from('<I',b,k)
        if kb<=a<kb+kz and A[0]<=a: print('   +%x %08x %s'%(k,a,nm(a)))
