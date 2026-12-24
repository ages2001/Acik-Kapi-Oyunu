#!/usr/bin/env python3
"""prof.py PROGRAM [SAMPLES] [GAP] : where the guest's processor is - samples of EIP through the QEMU monitor, by module of PROGRAM (no debugger needed)
MAPS=REXSHIM.DLL:/path/REXSHIM.map,... : functions of these modules (wlink map files)   VM= the machine's folder"""
import socket, json, sys, time, re, os, collections, bisect
s = socket.socket(socket.AF_UNIX); s.connect(os.environ['VM'] + '/q.sock'); f = s.makefile('rw'); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r.get('return', '')
cmd("qmp_capabilities")
H = lambda c: cmd("human-monitor-command", **{"command-line": c})
def mem(a, n):                      # n dwords, [] if not mapped
    t = H('x /%dxw 0x%x' % (n, a))
    if 'Cannot' in t: return []
    return [int(x, 16) for l in t.splitlines() for x in re.findall(r'0x([0-9a-f]{8})', l.split(':', 1)[1])]
def text(a, n):
    v = mem(a, (n + 3) // 4); return b''.join(x.to_bytes(4, 'little') for x in v)[:n].decode('utf-16le', 'replace')
def regs():
    t = H('info registers'); g = lambda p: int(re.search(p, t).group(1), 16)
    return g(r'EIP=([0-9a-f]+)'), g(r'CR3=([0-9a-f]+)'), g(r'FS =[0-9a-f]+ ([0-9a-f]+)'), g(r'CPL=(\d)'), g(r'HLT=(\d)'), g(r'ESP=([0-9a-f]+)'), g(r'EBP=([0-9a-f]+)')
want = sys.argv[1].upper(); N = int(sys.argv[2]) if len(sys.argv) > 2 else 300; gap = float(sys.argv[3]) if len(sys.argv) > 3 else 0.03
mods = None; names = {}
def look(fs):
    peb = (mem(fs + 0x30, 1) or [0])[0]
    if not peb: return None
    pp = (mem(peb + 0x10, 1) or [0])[0]; v = mem(pp + 0x38, 2)
    if not v: return None
    b = v[1] if v[1] > 0x10000 else v[1] + pp; nm = text(b, min(v[0] & 0xffff, 200)).upper().split('\\')[-1]
    r = []; ld = mem(peb + 0xc, 1)
    if not ld: return nm, r
    hd = ld[0] + 0xc; e = (mem(hd, 1) or [0])[0]; k = 0
    while e and e != hd and k < 200:
        m = mem(e, 14)
        if len(m) < 14: break
        base, nlen, nbuf = m[6], m[11] & 0xffff, m[12]; h = (mem(base + 0x3c, 1) or [0])[0]; size = (mem(base + h + 0x50, 1) or [0])[0] if 0 < h < 0x2000 else 0
        r.append((base, size, text(nbuf, min(nlen, 60)) if nbuf else '?')); e = m[0]; k += 1
    return nm, sorted(r)
c = collections.Counter(); fn = collections.Counter(); procs = {}; idle = kern = 0; jit = collections.Counter()
maps = {}
for x in filter(None, os.environ.get('MAPS', '').split(',')):
    m, p = x.split(':'); L = []
    for l in open(p, encoding='latin-1'):
        q = re.match(r'^0001:([0-9a-f]{8})[+*]?\s+(\S+)', l)
        if q: L.append((int(q.group(1), 16) + 0x1000, q.group(2)))
    maps[m.upper()] = sorted(L)
for i in range(N):
    eip, cr3, fs, cpl, hlt, esp, ebp = regs()
    if hlt: idle += 1
    elif cpl == 0: kern += 1; c['kernel (%s)' % procs.get(cr3, ['?'])[0]] += 1
    else:
        if cr3 not in procs or (procs[cr3][0].startswith(want) and not procs[cr3][1]):
            H('stop'); e2, c2, f2, cp2, h2, _, _ = regs()
            if cp2 == 3:
                q = look(f2)
                if q: procs[c2] = q
            H('cont')
        p = procs.get(cr3)
        if not p: c['?'] += 1
        elif not p[0].startswith(want): c['other program ' + p[0]] += 1
        else:
            for b, z, n in p[1]:
                if b <= eip < b + z:
                    c[n] += 1; k = n.upper()
                    if k in maps:
                        j = bisect.bisect_right(maps[k], (eip - b, '~')) - 1; fn[k + ' ' + (maps[k][j][1] if j >= 0 else '?')] += 1
                    else: fn['%s+%x' % (n, (eip - b) & ~0xff)] += 1
                    break
            else: c['(no module: compiled Java code)'] += 1; jit['%x' % (eip & ~0xfff)] += 1
    time.sleep(gap)
print('%d samples: idle %d%%' % (N, 100 * idle // N))
for k, v in c.most_common(14): print('%5.1f%%  %s' % (100.0 * v / N, k))
print('--- places'); 
for k, v in fn.most_common(int(os.environ.get('TOP', '24'))): print('%5.1f%%  %s' % (100.0 * v / N, k))
if os.environ.get('MODS'):
    for k, v in procs.items(): print(hex(k), v[0], len(v[1])); [print('   %08x %8x %s' % m) for m in v[1]]
print('--- code outside modules:', ' '.join('%s:%d' % x for x in jit.most_common(12)))
