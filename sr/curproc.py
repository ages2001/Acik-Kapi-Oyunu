import sys, json, socket, re
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw')
f.readline(); f.write(json.dumps({"execute": "qmp_capabilities"}) + "\n"); f.flush(); f.readline()
def hmp(c):
    f.write(json.dumps({"execute": "human-monitor-command", "arguments": {"command-line": c}}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r: return r['return']
def mem(a, n):
    o = hmp("x/%dxb 0x%x" % (n, a)); b = bytearray()
    for line in o.splitlines():
        if ':' in line: b += bytes(int(x, 16) for x in line.split(':')[1].split())
    return bytes(b)
th = int(sys.argv[2], 16)
t = mem(th, 0x200)
import struct
cands = set()
for off in range(0, 0x200, 4):
    v = struct.unpack_from('<I', t, off)[0]
    if 0xf5000000 <= v < 0xff000000 and v != th: cands.add((off, v))
for off, v in sorted(cands):
    p = mem(v, 0x300)
    m = re.findall(rb'[A-Za-z0-9_~.]{4,}\.(?:EXE|exe)', p)
    if m: print(hex(off), hex(v), m[:3])
