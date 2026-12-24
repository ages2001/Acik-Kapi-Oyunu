import socket,json,re,sys,time,collections
s=socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/os/q.sock'); f=s.makefile('rw')
f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline()
def hmp(c):
    f.write(json.dumps({'execute':'human-monitor-command','arguments':{'command-line':c}})+'\n'); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r: return r['return']
C=collections.Counter(); S=collections.Counter()
for i in range(int(sys.argv[1])):
    hmp('stop'); r=hmp('info registers'); e=re.search(r'EIP=([0-9a-f]+)',r).group(1); sp=int(re.search(r'ESP=([0-9a-f]+)',r).group(1),16); C[e]+=1
    t=hmp('x/40xw 0x%x'%sp); hmp('cont')
    w=[x for l in t.splitlines() if ':' in l for x in re.findall(r'0x([0-9a-f]{8})',l.split(':',1)[1])]
    S[' '.join([x for x in w if x[:4] in ('c000','c001','c002','c10d','c003','c002') or (x>='c1000000' and x<'c1200000')][:9])]+=1
    time.sleep(0.02)
print(' '.join('%s:%d'%k for k in sorted(C.items())))
for k,v in S.most_common(14): print(v,k)
