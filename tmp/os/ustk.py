import socket,json,sys,time,re,collections,struct
s=socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/os/q.sock'); f=s.makefile('rw')
f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline()
def cmd(o):
    f.write(json.dumps(o)+'\n'); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r: return r['return']
        if 'error' in r: return ''
def hmp(c): return cmd({"execute":"human-monitor-command","arguments":{"command-line":c}})
def words(a,n):
    t=hmp('x /%dwx 0x%x'%(n,a)); return [int(x,16) for x in re.findall(r'0x([0-9a-f]{8})',t)]
n=int(sys.argv[1]); lo,hi=int(sys.argv[2],16),int(sys.argv[3],16); out=collections.Counter(); hlt=0; other=0
for i in range(n):
    cmd({"execute":"stop"})
    r=hmp('info registers'); g=lambda k:int(re.search(k+r'=([0-9a-f]+)',r).group(1),16)
    e,sp=g('EIP'),g('ESP'); cpl=re.search(r'CPL=(\d)',r).group(1); us=None
    if re.search(r'HLT=1',r): hlt+=1
    if cpl=='3' and e<0xc0000000: us=sp; fr=[e]
    else:
        w=words(sp,1024); fr=[]
        for k in range(len(w)-4):
            if w[k+1]&0xffff==0x137 and w[k+4]&0xffff==0x13f: us=w[k+3]; fr=[w[k]]; break
    if us:
        u=words(us,400); c=[x for x in fr+u if lo<=x<hi][:4]
        out[tuple('%x'%x for x in c)]+=1
    else: other+=1
    cmd({"execute":"cont"}); time.sleep(0.05)
print('halted',hlt,'no user stack',other)
for a,v in out.most_common(40): print(v,' '.join(a))
