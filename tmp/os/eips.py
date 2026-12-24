import socket,json,re,sys,time,collections
n=int(sys.argv[1]) if len(sys.argv)>1 else 60
s=socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/os/q.sock'); f=s.makefile('rw')
f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline()
def hmp(c):
    f.write(json.dumps({'execute':'human-monitor-command','arguments':{'command-line':c}})+'\n'); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r: return r['return']
C=collections.Counter(); cr=collections.Counter()
for i in range(n):
    r=hmp('info registers'); e=re.search(r'EIP=([0-9a-f]+).*?CPL=(\d)',r,re.S); c=re.search(r'CR3=([0-9a-f]+)',r); h=re.search(r'HLT=(\d)',r).group(1)
    C[(e.group(1)[:5]+'...',e.group(2),h)]+=1; cr[c.group(1)]+=1; time.sleep(0.05)
for k,v in C.most_common(14): print(v,k)
print(cr.most_common(5))
