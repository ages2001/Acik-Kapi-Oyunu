# prof.py SOCK N [X Y]: samples the guest's EIP N times (gas held at X,Y); counts pictures that differ
import socket, json, sys, time, re, collections
s=socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f=s.makefile('rw'); f.readline()
def cmd(ex,**a):
    f.write(json.dumps({"execute":ex,"arguments":a})+"\n"); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
cmd("qmp_capabilities")
def btn(d): cmd("input-send-event",events=[{"type":"btn","data":{"down":d,"button":"left"}}])
hold=len(sys.argv)>3
if hold: btn(True)
c=collections.Counter(); t=time.time()
for i in range(int(sys.argv[2])):
    r=cmd("human-monitor-command",**{"command-line":"info registers"})['return']; m=re.search(r'EIP=([0-9a-f]+)',r); c[int(m.group(1),16)]+=1; time.sleep(0.013+(i%7)*0.001)
if hold: btn(False)
print('%.1f s'%(time.time()-t))
g=collections.Counter()
for a,n in c.items(): g[a>>16]+=n
print('64K:',' '.join('%04x:%d'%(a,n) for a,n in g.most_common(30)))
g=collections.Counter()
for a,n in c.items(): g[a>>8]+=n
print('256:',' '.join('%06x:%d'%(a,n) for a,n in g.most_common(40)))
