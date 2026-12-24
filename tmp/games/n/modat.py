"""modat.py ADDR: the image an address of the running thread's process belongs to (looks back for MZ on 64 KB steps; samples until the right process runs)"""
import socket, json, sys, re, os, time
s = socket.socket(socket.AF_UNIX); s.connect(os.environ['VM'] + '/q.sock'); f = s.makefile('rw'); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r.get('return', '')
cmd("qmp_capabilities"); H = lambda c: cmd("human-monitor-command", **{"command-line": c})
a = int(sys.argv[1], 16)
def w(x, n=1):
    t = H('x /%dxw 0x%x' % (n, x)); return [] if 'Cannot' in t else [int(q, 16) for l in t.splitlines() for q in re.findall(r'0x([0-9a-f]{8})', l.split(':', 1)[1])]
for k in range(400):
    H('stop')
    if w(a):
        b = a & ~0xFFFF
        while b > 0 and (a - b) < 0x2000000:
            v = w(b)
            if v and (v[0] & 0xFFFF) == 0x5A4D:
                pe = (w(b + 0x3C) or [0])[0]; sz = (w(b + pe + 0x50) or [0])[0]; ts = (w(b + pe + 8) or [0])[0]
                H('cont'); print(hex(b), 'size', hex(sz), 'link time', hex(ts), 'offset', hex(a - b)); sys.exit()
            b -= 0x10000
    H('cont'); time.sleep(0.02)
