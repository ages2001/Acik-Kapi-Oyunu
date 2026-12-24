"""who.py N LO HI LO2 HI2...: samples with EIP in user mode; the first return addresses on the stack inside [LO,HI) ranges"""
import socket, json, sys, time, re, os, collections
s = socket.socket(socket.AF_UNIX); s.connect(os.environ['VM'] + '/q.sock'); f = s.makefile('rw'); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r.get('return', '')
cmd("qmp_capabilities"); H = lambda c: cmd("human-monitor-command", **{"command-line": c})
A=[int(x,16) for x in sys.argv[2:]]; R=list(zip(A[::2],A[1::2])); C=collections.Counter()
for i in range(int(sys.argv[1])):
    t=H('info registers'); g=lambda p:int(re.search(p,t).group(1),16)
    if int(re.search(r'CPL=(\d)',t).group(1))==3:
        e=g(r'EIP=([0-9a-f]+)'); sp=g(r'ESP=([0-9a-f]+)')
        m=H('x /120xw 0x%x'%sp); v=[int(x,16) for l in m.splitlines() for x in re.findall(r'0x([0-9a-f]{8})',l.split(':',1)[-1])]
        k=[hex(x) for x in v if any(a<=x<b for a,b in R)][:3]
        C[(hex(e&~0xfff),)+tuple(k)]+=1
    time.sleep(0.02)
for k,n in C.most_common(25): print(n,k)
