import socket, json, sys, time, re, os, collections
s = socket.socket(socket.AF_UNIX); s.connect(os.environ['VM'] + '/q.sock'); f = s.makefile('rw'); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r.get('return', '')
cmd("qmp_capabilities"); H = lambda c: cmd("human-monitor-command", **{"command-line": c})
C=collections.Counter(); L=collections.defaultdict(collections.Counter)
for i in range(int(sys.argv[1])):
    t=H('info registers'); g=lambda p:int(re.search(p,t).group(1),16)
    cpl=int(re.search(r'CPL=(\d)',t).group(1)); fs=g(r'FS =[0-9a-f]+ ([0-9a-f]+)'); 
    if cpl==3: C[(cpl,hex(fs))]+=1; L[hex(fs)][hex(g(r'EIP=([0-9a-f]+)')&~0xff)]+=1
    else: C[(0,'')]+=1
    time.sleep(0.05)
for k,v in C.most_common(20): print(k,v,L[k[1]].most_common(6))
