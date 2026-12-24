import sys, json, socket, re
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write(json.dumps({"execute": "qmp_capabilities"}) + "\n"); f.flush(); f.readline()
def hmp(c):
    f.write(json.dumps({"execute": "human-monitor-command", "arguments": {"command-line": c}}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r: return r['return']
def rd(a):
    o = hmp("x/1xw 0x%x" % a); m = re.search(r':\s*0x([0-9a-f]+)', o); return int(m.group(1), 16) if m else None
ebp = int(sys.argv[2], 16)
for i in range(25):
    n = rd(ebp); r = rd(ebp + 4)
    if n is None: break
    a = [rd(ebp + 8 + 4 * k) for k in range(4)]
    print("%08x ret=%08x args=%s" % (ebp, r or 0, " ".join("%08x" % (x or 0) for x in a)))
    if n <= ebp or n - ebp > 0x10000: break
    ebp = n
