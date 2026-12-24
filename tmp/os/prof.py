import socket,json,re,sys,time,collections
n=int(sys.argv[1]) if len(sys.argv)>1 else 300
s=socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/os/q.sock'); f=s.makefile('rw')
f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline()
def hmp(c):
    f.write(json.dumps({'execute':'human-monitor-command','arguments':{'command-line':c}})+'\n'); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r: return r['return']
C=collections.Counter(); K=collections.Counter()
for i in range(n):
    r=hmp('info registers'); e=re.search(r'EIP=([0-9a-f]+).*?CPL=(\d)',r,re.S); h=re.search(r'HLT=(\d)',r).group(1)
    a=int(e.group(1),16)
    k='HLT' if h=='1' else 'REXLDR %06x'%(a>>8<<8) if 0x400000<=a<0x480000 else 'KERNEL32 %06x'%(a>>8<<8) if 0xbff70000<=a<0xbffe0000 else 'VMM/VxD %05x'%(a>>12) if a>=0xc0000000 else 'other %05x'%(a>>12)
    C[k]+=1; K[k.split()[0]]+=1; time.sleep(0.03)
print(dict(K)); print('\n'.join('%4d %s'%(v,k) for k,v in C.most_common(28)))
