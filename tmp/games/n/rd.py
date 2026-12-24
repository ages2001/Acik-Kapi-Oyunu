"""rd.py EIPREGEX ADDR... : dwords of the program whose code matches, read while it runs"""
import socket,json,re,sys,struct,os
s=socket.socket(socket.AF_UNIX); s.connect(os.environ.get('VM','/home/claude/vm/games')+'/q.sock'); f=s.makefile('rw'); f.readline()
def cmd(ex,**a):
    f.write(json.dumps({"execute":ex,"arguments":a})+"\n"); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r or 'error' in r: return r.get('return','')
cmd("qmp_capabilities"); H=lambda c: cmd("human-monitor-command",**{"command-line":c})
for n in range(3000):
    cmd("stop"); t=H('info registers')
    if re.search('EIP='+sys.argv[1],t): break
    cmd("cont")
else: sys.exit('not met')
try:
    for a in sys.argv[2:]:
        k=1
        if ':' in a: a,k=a.split(':'); k=int(k)
        r=H('x /%dxw 0x%s'%(k,a)); v=[int(x,16) for l in r.splitlines() for x in re.findall(r'0x([0-9a-f]{8})',l.split(':',1)[1])]
        print(a,' '.join('%08x'%x for x in v),'f',' '.join('%g'%struct.unpack('<f',struct.pack('<I',x))[0] for x in v[:2]), 'd %g'%struct.unpack('<d',struct.pack('<II',*v[:2]))[0] if k>1 else '')
finally: cmd("cont")
