#!/usr/bin/env python3
"""stk.py N CR3 [SHIMBASE MAP] : N samples; for those in user mode of the process CR3 the return addresses on the stack, by function
(exports of the DLLs in /tmp/office/nt and runtime/rosrt, REXSHIM's functions from its map)"""
import sys, re, subprocess, collections, os, bisect, struct
import pefile
VM = os.environ.get('VM', '/home/claude/vm/office'); n = int(sys.argv[1]); cr3 = sys.argv[2]; Q = ['python3', '/home/claude/sr/qmp.py', VM + '/q.sock', 'hmp']
def hmp(c): return subprocess.run(Q + [c], capture_output=True, text=True).stdout
mods = []
def add(f, base=None, name=None):
    p = pefile.PE(f, fast_load=True); p.parse_data_directories([0]); b = base or p.OPTIONAL_HEADER.ImageBase
    ex = sorted((e.address, (e.name or b'#%d' % e.ordinal).decode()) for e in p.DIRECTORY_ENTRY_EXPORT.symbols if e.address); mods.append((b, b + p.OPTIONAL_HEADER.SizeOfImage, name or os.path.basename(f).upper(), [a for a, _ in ex], [x for _, x in ex])); p.close()
for d in ('GDI32', 'USER32', 'KERNEL32', 'NTDLL'): add('/tmp/office/nt/%s.DLL' % d)
for d in ('usp10', 'riched20', 'msvcrt', 'gdiplus', 'comctl32'): add('/home/claude/wt/office/runtime/rosrt/%s.dll' % d)
if len(sys.argv) > 4:
    b = int(sys.argv[3], 16); s = []
    for ln in open(sys.argv[4], errors='replace'):
        m = re.match(r'^([0-9a-f]{8})[*+s]?\s+(\S+)', ln)
        if m and int(m[1], 16) >= 0x401000: s.append((int(m[1], 16) - 0x400000, m[2]))
    s.sort(); mods.insert(0, (b, b + 0x190000, 'REXSHIM', [a for a, _ in s], [x for _, x in s]))
def nm(a):
    for lo, hi, m, A, N in mods:
        if lo + 0x1000 <= a < hi: k = bisect.bisect_right(A, a - lo) - 1; return m + '!' + (N[k] if k >= 0 else '?')
C = collections.Counter(); T = collections.Counter(); P = collections.Counter()
for i in range(n):
    r = hmp('info registers'); m = re.search(r'EIP=([0-9a-f]{8})', r); c = re.search(r'CR3=([0-9a-f]{8})', r); e = re.search(r'ESP=([0-9a-f]{8})', r)
    if not m or c[1] != cr3 or int(m[1], 16) >= 0x80000000: T['other'] += 1; continue
    x = hmp('x /220xw 0x' + e[1]); w = [int(v, 16) for ln in x.splitlines() if ':' in ln for v in re.findall(r'0x([0-9a-f]{8})', ln.split(':', 1)[1])]
    T['sampled'] += 1; seen = []; g = None
    for v in [int(m[1], 16)] + w:
        t = nm(v)
        if t and t not in seen: seen.append(t)
    for t in seen: C[t] += 1
    P[' < '.join([t for t in seen if t.startswith(('GDI32', 'REXSHIM', 'USP10', 'RICHED20'))][:7])] += 1
print(dict(T))
for k, v in C.most_common(28): print('%4d %s' % (v, k))
print('--- chains'); 
for k, v in P.most_common(10): print('%4d %s' % (v, k[:330]))
