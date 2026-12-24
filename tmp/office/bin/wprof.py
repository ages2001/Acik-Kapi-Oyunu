#!/usr/bin/env python3
"""wprof.py PROGRAM N [tid=T] [map=REXSHIM.map] [gap=SECS] : wall-clock profile of one thread of the guest, waiting included.
Each sample takes the thread's user stack - from the registers when it runs, else from the trap frame on its kernel stack - and names
the functions on it (exports of NT 3.1's DLLs, REXSHIM's map).  Shown: how often each function is on the stack, the innermost
chains, and the places in the program's own modules they are called from.  by ages2001"""
import sys, os, re, struct, socket, json, time, bisect, collections
os.environ['KEEP'] = ''; import subprocess, mmap
arg = dict(a.split('=', 1) for a in sys.argv[1:] if '=' in a); pos = [a for a in sys.argv[1:] if '=' not in a]
VM = os.environ['VM']; NAME = pos[0].upper(); CNT = int(pos[1]); GAP = float(arg.get('gap', '0.05')); ram = '/tmp/office/ram.bin'; MB = int(os.environ.get('MEM', '384'))
s = socket.socket(socket.AF_UNIX); s.connect(VM + '/q.sock'); F = s.makefile('rw'); F.readline(); F.write('{"execute":"qmp_capabilities"}\n'); F.flush(); F.readline()
def hmp(c):
    F.write(json.dumps({"execute": "human-monitor-command", "arguments": {"command-line": c}}) + "\n"); F.flush()
    while True:
        r = json.loads(F.readline())
        if 'return' in r or 'error' in r: return r.get('return', '')
hmp('pmemsave 0 0x%x "%s"' % (MB << 20, ram))
src = open('/tmp/office/bin/tdump.py').read(); a = src.index('import mmap'); b = src.index('def where('); exec(src[a:b].replace("sys.exit('no page directory found')", "sys.exit('no directory')"))
P = [p for p in P]; sel = None
for p in P:
    tebs = [v for v in range(0x7ff00000, 0x7ffff000, 0x1000) if p.v2p(v) is not None and p.u32(v + 0x18) == v]
    if not tebs: continue
    peb = p.u32(tebs[-1] + 0x30)
    if p.u32(peb + 0xc) == 0: continue
    pp = p.u32(peb + 0x10); L = p.u32(pp + 0x38) & 0xffff; B = p.u32(pp + 0x3c); B = B + pp if B < 0x10000 else B
    nm = p.rd(B, min(L, 400)).decode('utf-16le', 'replace')
    if NAME in nm.upper(): sel = (p, tebs, peb, nm)
if not sel: sys.exit('no process ' + NAME)
p, tebs, peb, nm = sel; mods = p.mods(peb); tid = int(arg['tid']) if 'tid' in arg else min(p.u32(t + 0x24) for t in tebs)
teb = [t for t in tebs if p.u32(t + 0x24) == tid][0]; hi, lo = p.u32(teb + 4), p.u32(teb + 8); ist = p.thr.get(teb, (0, 0))[0]
print('%s cr3=%08x tid %d stack %x-%x' % (nm, p.d, tid, lo, hi))
def rdp(pa, n):          # physical memory, now
    o = b''.join(struct.pack('<I', int(v, 16)) for ln in hmp('xp /%dxw 0x%x' % (n // 4, pa)).splitlines() if ':' in ln for v in re.findall(r'0x([0-9a-f]{8})', ln.split(':', 1)[1])); return o
tl = {}
def v2p(d, va):
    k = (d, va >> 12)
    if k not in tl:
        e = struct.unpack('<I', rdp(d + (va >> 22) * 4, 4))[0]; r = None
        if e & 1:
            if e & 0x80: r = (e & 0xFFC00000) + (va & 0x3FF000)
            else:
                t = struct.unpack('<I', rdp((e & 0xFFFFF000) + ((va >> 12) & 1023) * 4, 4))[0]; r = t & 0xFFFFF000 if t & 1 else None
        tl[k] = r
    return None if tl[k] is None else tl[k] + (va & 4095)
def rdv(d, va, n):
    o = b''
    while n > 0:
        k = min(n, 4096 - (va & 4095)); q = v2p(d, va)
        if q is None: return o
        o += rdp(q, k); va += k; n -= k
    return o
# names
sym = {}
import pefile
def exports(f):
    q = pefile.PE(f, fast_load=True); q.parse_data_directories([0]); e = sorted((x.address, (x.name or b'#%d' % x.ordinal).decode()) for x in q.DIRECTORY_ENTRY_EXPORT.symbols if x.address); q.close(); return [x for x, _ in e], [y for _, y in e]
for f in ('GDI32', 'USER32', 'KERNEL32', 'NTDLL'): sym[f + '.DLL'] = exports('/tmp/office/nt/%s.DLL' % f)
RR = os.environ.get('REPO', '/home/claude/wt/office') + '/runtime/rosrt/'
for b0, sz, n in mods:
    if n.upper() not in sym and os.path.exists(RR + n.lower()): 
        try: sym[n.upper()] = exports(RR + n.lower())
        except Exception: pass
if 'map' in arg:
    L = []; B0 = 0x400000
    for ln in open(arg['map'], errors='replace'):
        m = re.match(r'^BEGTEXT\s+CODE\s+AUTO\s+([0-9a-f]{8})', ln)
        if m: B0 = int(m[1], 16) - 0x1000
        m = re.match(r'^([0-9a-f]{8})[*+s]?\s+(\S+)', ln)
        if m and int(m[1], 16) >= B0 + 0x1000: L.append((int(m[1], 16) - B0, m[2]))
    L.sort(); sym['REXSHIM.DLL'] = ([x for x, _ in L], [y for _, y in L])
SYS = ('NTDLL.DLL', 'KERNEL32.DLL', 'USER32.DLL', 'GDI32.DLL', 'REXSHIM.DLL', 'REXCORE.DLL', 'CRTDLL.DLL', 'MSVCRT.DLL')
def name(v):
    for b0, sz, n in mods:
        if b0 <= v < b0 + sz:
            u = n.upper(); 
            if u in sym: k = bisect.bisect_right(sym[u][0], v - b0) - 1; return u.split('.')[0] + '!' + (sym[u][1][k] if k >= 0 else '?'), u
            return '%s+%x' % (u, v - b0), u
    return None, None
cc = {}
def iscall(v):
    if v not in cc:
        pre = rdv(p.d, v - 7, 7); pre = b'' if len(pre) < 4 else pre
        if v % 4 == 3 or True:
            q = rdv(p.d, (v - 8) & ~3, 12); o = v - 7 - ((v - 8) & ~3); pre = q[o:o + 7]
        cc[v] = len(pre) == 7 and (pre[2] == 0xe8 or (pre[5] == 0xff and pre[6] & 0x38 == 0x10) or (pre[4] == 0xff and pre[5] & 0x38 == 0x10) or (pre[1] == 0xff and pre[2] & 0x38 == 0x10) or (pre[0] == 0xff and pre[1] & 0x38 == 0x10))
    return cc[v]
C = collections.Counter(); O = collections.Counter(); S2 = collections.Counter(); T = collections.Counter(); S = collections.Counter(); t0 = time.time()
for i in range(CNT):
    r = hmp('info registers'); eip = int(re.search(r'EIP=([0-9a-f]{8})', r)[1], 16); cr3 = int(re.search(r'CR3=([0-9a-f]{8})', r)[1], 16); esp = int(re.search(r'ESP=([0-9a-f]{8})', r)[1], 16); hlt = 'HLT=1' in r
    st = 'waiting'
    if cr3 == p.d and eip < 0x80000000 and lo - 0x20000 <= esp < hi: sp, ip, st = esp, eip, 'running'
    else:
        k = rdv(p.d, ist - 0x400, 0x400); q = struct.unpack('<%dI' % (len(k) // 4), k); fr = None
        for j in range(len(q) - 6, 2, -1):
            if q[j + 1] == 0x1b and q[j + 4] == 0x23 and q[j] < 0x80000000 and lo - 0x20000 <= q[j + 3] < hi: fr = (q[j], q[j + 3]); break
        if not fr: T['no frame'] += 1; tl.clear(); continue
        ip, sp = fr
        if hlt: st = 'waiting, machine idle'
        elif cr3 == p.d: st = 'in the kernel'
    T[st] += 1
    blk = rdv(p.d, sp & ~3, min(hi - (sp & ~3), int(arg.get('stack', '1792')))); chain = []; own = None; fi = name(ip)[0]
    if fi: chain.append(fi)
    for j in range(0, len(blk) - 3, 4):
        v = struct.unpack_from('<I', blk, j)[0]; n, u = name(v)
        if n and iscall(v):
            if n not in chain: chain.append(n)
            if u not in SYS and not own: own = n
    for n in chain: C[n] += 1
    S2[' < '.join(chain)] += 1; O[own] += 1; S[' < '.join(chain[:int(arg.get('depth', '6'))])] += 1
    if i % 40 == 39: tl.clear()
    time.sleep(GAP)
print('%.1f s' % (time.time() - t0), dict(T)); W = sum(v for k, v in T.items() if k != 'no frame') or 1
print('--- on the stack'); [print('%5.1f%% %s' % (100 * v / W, k)) for k, v in C.most_common(int(arg.get('top', '34')))]
print('--- called from'); [print('%5.1f%% %s' % (100 * v / W, k)) for k, v in O.most_common(14)]
if 'only' in arg:
    print('--- only ' + arg['only']); X = collections.Counter()
    for k, v in S2.items(): X[' < '.join(z for z in k.split(' < ') if arg['only'].upper() in z.upper())[:600]] += v
    for k, v in X.most_common(14): print('%5.1f%% %s' % (100 * v / W, k))
print('--- innermost'); [print('%5.1f%% %s' % (100 * v / W, k[:300])) for k, v in S.most_common(int(arg.get('chains', '16')))]
os.unlink(ram)
