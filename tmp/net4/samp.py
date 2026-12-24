import socket,json,re,sys,time,collections
S=sys.argv[1]; N=int(sys.argv[2]); want=sys.argv[3] if len(sys.argv)>3 else None
s=socket.socket(socket.AF_UNIX); s.connect(S); f=s.makefile('rw')
f.readline(); 
def q(c,**a):
    f.write(json.dumps({'execute':c,'arguments':a})+'\n'); f.flush()
    while 1:
        r=json.loads(f.readline())
        if 'return' in r or 'error' in r: return r.get('return',r)
q('qmp_capabilities')
h=lambda c:q('human-monitor-command',**{'command-line':c})
cnt=collections.Counter()
for i in range(N):
    r=h('info registers'); m=re.search(r'EIP=([0-9a-f]+)',r); e=int(m[1],16); esp=int(re.search(r'ESP=([0-9a-f]+)',r)[1],16)
    cnt[e>>12]+=1
    if want and any(lo<=e<hi for lo,hi in [tuple(int(x,16) for x in w.split('-')) for w in want.split(',')]):
        st=h('x /160wx 0x%x'%esp); w=[int(x,16) for x in re.findall(r'0x([0-9a-f]{8})',st)]
        print('%08x'%e,' '.join('%08x'%x for x in w if 0x10000000<x<0x7ffd0000)[:900])
    time.sleep(0.05)
print(" ".join("%x:%d"%(k,v) for k,v in cnt.most_common(40)))
