import socket,json,re,sys,time,collections
s=socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/os/q.sock'); f=s.makefile('rw')
f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline()
def hmp(c):
    f.write(json.dumps({'execute':'human-monitor-command','arguments':{'command-line':c}})+'\n'); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r: return r['return']
C=collections.Counter(); last=None
for i in range(150):
    r=hmp('info registers'); C[re.search(r'EIP=([0-9a-f]+)',r).group(1)]+=1; last=r; time.sleep(0.02)
print(' '.join('%s:%d'%k for k in sorted(C.items())))
print(last[:900])
sp=int(re.search(r'ESP=([0-9a-f]+)',last).group(1),16)
print(hmp('x/48xw 0x%x'%sp))
