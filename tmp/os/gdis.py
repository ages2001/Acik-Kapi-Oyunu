import socket,json,sys,re,subprocess
s=socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/os/q.sock'); f=s.makefile('rw')
f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline()
def hmp(c):
    f.write(json.dumps({'execute':'human-monitor-command','arguments':{'command-line':c}})+'\n'); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r: return r['return']
def mem(a,n):
    out=b''
    t=hmp('x/%dxb 0x%x'%(n,a))
    for l in t.splitlines():
        if ':' in l: out+=bytes(int(x,16) for x in re.findall(r'0x([0-9a-f]{2})\b',l.split(':',1)[1]))
    return out
for a in sys.argv[1:]:
    x,n=a.split(','); x=int(x,16); b=mem(x,int(n)); open('/tmp/os/_d.bin','wb').write(b)
    print('--- %x'%x); r=subprocess.run(['objdump','-D','-b','binary','-m','i386','-M','intel','--adjust-vma=0x%x'%x,'/tmp/os/_d.bin'],capture_output=True,text=True).stdout
    for l in r.splitlines()[7:]: print(re.sub(r'\t[0-9a-f ]{2,}\t','  ',l))
