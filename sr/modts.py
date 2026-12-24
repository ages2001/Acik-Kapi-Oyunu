import sys, json, socket, re
# print the PE timestamp and SizeOfImage of the kernel module at each given base (QMP hmp)
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write(json.dumps({"execute": "qmp_capabilities"}) + "\n"); f.flush(); f.readline()
def hmp(c):
    f.write(json.dumps({"execute": "human-monitor-command", "arguments": {"command-line": c}}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r: return r['return']
def rd(a):
    o = hmp("x/1xw 0x%x" % a); m = re.search(r':\s*0x([0-9a-f]+)', o); return int(m.group(1), 16) if m else None
for b in sys.argv[2:]:
    b = int(b, 16); e = rd(b + 0x3c)
    if e is None: print(hex(b), "-"); continue
    print(hex(b), "ts=%08x size=%x" % (rd(b + e + 8), rd(b + e + 0x50)))
