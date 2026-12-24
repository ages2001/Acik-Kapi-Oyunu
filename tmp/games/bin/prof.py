#!/usr/bin/env python3
"""prof.py N [SECS]: sample the guest's EIP N times; user samples by module + function range, kernel samples together"""
import socket, json, sys, time, re, struct
from collections import Counter
s = socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/games/q.sock'); f = s.makefile('rw')
f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
def hmp(c): return cmd("human-monitor-command", **{"command-line": c}).get('return', '')
def regs():
    t = hmp('info registers')
    g = lambda n: int(re.search(n + r'\s*=\s*([0-9a-f]+)', t).group(1), 16)
    fs = int(re.search(r'FS =[0-9a-f]+ ([0-9a-f]+)', t).group(1), 16)
    return g('EIP'), g('CR3'), fs, int(re.search(r'CPL=(\d)', t).group(1)), g('ESP'), 'HLT=1' in t
def mem(a, n):
    out = b''
    for l in hmp('x /%dbx 0x%x' % (n, a)).splitlines():
        if ':' in l:
            try: out += bytes(int(x, 16) for x in l.split(':')[1].split())
            except ValueError: return b''
    return out
def u32(a): b = mem(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
def mods(fs):
    r = []; ldr = u32(u32(fs + 0x30) + 0xc); head = ldr + 0xc; e = u32(head); k = 0
    while e and e != head and k < 80:
        b = mem(e, 0x38)
        if len(b) < 0x38: break
        base, = struct.unpack_from('<I', b, 0x18); size = u32(base + u32(base + 0x3c) + 0x50) if base else 0; ln, = struct.unpack_from('<H', b, 0x2c); p, = struct.unpack_from('<I', b, 0x30)
        nm = mem(p, min(ln, 60)).decode('utf-16le', 'replace')
        if base: r.append((base, size, nm))
        e, = struct.unpack_from('<I', b, 0); k += 1
    return r
n = int(sys.argv[1]); dt = float(sys.argv[2]) if len(sys.argv) > 2 else 0.02
S = []; M = {}
for i in range(n):
    e, cr3, fs, cpl, esp, hlt = regs(); S.append((e, cr3, cpl, hlt)); time.sleep(dt)
c = Counter(x[1] for x in S if x[2] == 3)
for cr3 in [k for k, v in c.most_common(4)]:
    for t in range(400):
        cmd('stop'); e, c3, fs, cpl, esp, hlt = regs()
        if c3 == cr3 and cpl == 3 and 0x7ff00000 <= fs < 0x80000000: M[cr3] = mods(fs); cmd('cont'); break
        cmd('cont'); time.sleep(0.01)
def nm(cr3, e):
    for b, z, m in M.get(cr3, []):
        if b <= e < b + z: return m, e - b
    return '?', e
print('%d samples: idle %d, kernel %d, user %d' % (n, sum(x[3] for x in S), sum(1 for x in S if x[2] == 0 and not x[3]), sum(1 for x in S if x[2] == 3)))
mc = Counter(); fc = Counter()
for e, cr3, cpl, hlt in S:
    if cpl == 3: m, o = nm(cr3, e); mc[(cr3, m)] += 1; fc[(m, o & ~0x3f)] += 1
for (cr3, m), v in mc.most_common(14): print('  %5.1f%% %-16s (process %x)' % (100.0 * v / n, m, cr3))
print('hot places (64 bytes each):', ', '.join('%s+%x %d' % (m, o, v) for (m, o), v in fc.most_common(24)))
kc = Counter((x[0] & ~0xff) for x in S if x[2] == 0 and not x[3]); print('kernel:', ', '.join('%x %d' % k for k in kc.most_common(10)))
