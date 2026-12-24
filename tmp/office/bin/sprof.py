#!/usr/bin/env python3
"""sprof.py SECS [prog=NAME] [map=NAME.EXE:FILE.map] [gap=S] : samples of the running guest, every process by name; for prog the call chains
on the user stack (also of a process that starts meanwhile).  The guest is stopped for each sample.  by ages2001"""
import sys, os, re, struct, socket, json, time, bisect, collections
arg = dict(a.split('=', 1) for a in sys.argv[1:] if '=' in a); secs = float(sys.argv[1]); VM = os.environ['VM']; want = arg.get('prog', '').upper(); gap = float(arg.get('gap', '0.03'))
s = socket.socket(socket.AF_UNIX); s.connect(VM + '/q.sock'); F = s.makefile('rw'); F.readline(); F.write('{"execute":"qmp_capabilities"}\n'); F.flush(); F.readline()
def q(ex, **a):
    F.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); F.flush()
    while True:
        r = json.loads(F.readline())
        if 'return' in r or 'error' in r: return r.get('return', '')
def hmp(c): return q("human-monitor-command", **{"command-line": c})
def words(va, n):
    return [int(v, 16) for ln in hmp('x /%dxw 0x%x' % (n, va)).splitlines() if ':' in ln and 'Cannot' not in ln for v in re.findall(r'0x([0-9a-f]{8})', ln.split(':', 1)[1])]
sym = {}
if 'map' in arg:
    for m in arg['map'].split(','):
        n, f = m.split(':'); L = []
        for ln in open(f, errors='replace'):
            g = re.match(r'^([0-9a-f]{8})[*+s]?\s+(\S+)', ln)
            if g and int(g[1], 16) >= 0x401000: L.append((int(g[1], 16) - 0x400000, g[2]))
        L.sort(); sym[n.upper()] = ([a for a, _ in L], [b for _, b in L])
import pefile
for f in ('GDI32', 'USER32', 'KERNEL32', 'NTDLL', 'ADVAPI32'):
    try:
        p = pefile.PE('/tmp/office/nt31/%s.DLL' % f if f == 'ADVAPI32' else '/tmp/office/nt/%s.DLL' % f, fast_load=True); p.parse_data_directories([0]); e = sorted((x.address, (x.name or b'#').decode()) for x in p.DIRECTORY_ENTRY_EXPORT.symbols if x.address); sym[f + '.DLL'] = ([a for a, _ in e], [b for _, b in e]); p.close()
    except Exception as x: print(f, x)
names = {}; mods = {}
def ident(cr3, fs):
    try: return ident2(cr3, fs)
    except Exception: return None
def ident2(cr3, fs):
    t = words(fs, 13)
    if len(t) < 13 or t[6] != fs: return None
    peb = t[12]; w = words(peb, 5); L = words(w[3] + 0xC, 1); pp = w[4]; n = words(pp + 0x38, 2); buf = n[1] if n[1] > 0x10000 else pp + n[1]
    cnt = (n[0] & 0xffff) // 2; u = b''.join(struct.pack('<I', x) for x in words(buf, cnt // 2 + 1)).decode('utf-16le', 'replace')[:cnt]
    names[cr3] = u.split('\\')[-1].upper() or '?'; ml = []; h = w[3] + 0xC; e = L[0]; k = 0
    while e != h and k < 60:
        x = words(e, 14)
        if len(x) < 14: break
        if x[6]:
            nl = x[11] & 0xffff; nb = x[12]; nm = b''.join(struct.pack('<I', y) for y in words(nb, nl // 4 + 1)).decode('utf-16le', 'replace')[:nl // 2]; ml.append((x[6], x[8], nm.upper()))
        e = x[0]; k += 1
    mods[cr3] = sorted(ml); return names[cr3]
def nm(cr3, a):
    for b, sz, n in mods.get(cr3, []):
        if b <= a < b + sz:
            if n in sym: k = bisect.bisect_right(sym[n][0], a - b) - 1; return n.split('.')[0] + '!' + (sym[n][1][k] if k >= 0 else '?')
            return '%s+%x' % (n, a - b)
C = collections.Counter(); S = collections.Counter(); O = collections.Counter(); t0 = time.time(); n = 0; seen = {}
def one():
    global n
    q('stop')
    r = hmp('info registers'); g = lambda k: int(re.search(k + r'=([0-9a-f]{8})', r)[1], 16); eip = g('EIP'); cr3 = g('CR3'); esp = g('ESP'); fs = int(re.search(r'FS =[0-9a-f]{4} ([0-9a-f]{8})', r)[1], 16); hlt = 'HLT=1' in r; n += 1
    if hlt: C['(idle)'] += 1; return
    if eip < 0x80000000:
        if cr3 not in names or seen.get(cr3, 0) % 20 == 0: ident(cr3, fs)
        seen[cr3] = seen.get(cr3, 0) + 1; who = names.get(cr3, '?'); C[who + ' user'] += 1
        if want and want in who:
            w = words(esp, 260); ch = [nm(cr3, eip) or '%x' % eip]
            for v in w:
                x = nm(cr3, v)
                if x and x != ch[-1] and x not in ch: ch.append(x)
            own = [x for x in ch if x.startswith(want.split('.')[0])]
            S[' < '.join(ch[:3])] += 1
            for x in own[:14]: O[x] += 1
    else: C[names.get(cr3, 'cr3 %x' % cr3) + ' kernel'] += 1
while time.time() - t0 < secs:
    try: one()
    finally: q('cont')
    time.sleep(gap)
print('%d samples' % n); [print('%5.1f%% %s' % (100 * v / n, k)) for k, v in C.most_common(16)]
if want: print('--- own functions on the stack'); [print('%4d %s' % (v, k)) for k, v in O.most_common(30)]; print('--- innermost'); [print('%4d %s' % (v, k[:200])) for k, v in S.most_common(14)]
