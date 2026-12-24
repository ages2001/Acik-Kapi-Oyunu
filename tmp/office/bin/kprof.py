#!/usr/bin/env python3
"""kprof.py N : samples of the guest's kernel, by exported function of NTOSKRNL (base 0x80100000) / HAL, with the return addresses of the kernel stack; and by process for user mode"""
import sys, re, subprocess, collections, os, bisect
import pefile
VM = os.environ['VM']; n = int(sys.argv[1]); Q = ['python3', '/home/claude/sr/qmp.py', VM + '/q.sock', 'hmp']
def hmp(c): return subprocess.run(Q + [c], capture_output=True, text=True).stdout
p = pefile.PE('/tmp/office/ntos31.exe', fast_load=True); p.parse_data_directories([0])
ex = sorted((e.address + 0x80100000, (e.name or b'#').decode()) for e in p.DIRECTORY_ENTRY_EXPORT.symbols if e.address); A = [a for a, _ in ex]; end = 0x80100000 + p.OPTIONAL_HEADER.SizeOfImage; p.close()
def nm(a):
    if 0x80101000 <= a < end: k = bisect.bisect_right(A, a) - 1; return '%s+%x' % (ex[k][1], a - A[k]) if k >= 0 else 'nt?'
C = collections.Counter(); T = collections.Counter(); S = collections.Counter(); X = {}
for i in range(n):
    r = hmp('info registers'); e = int(re.search(r'EIP=([0-9a-f]{8})', r)[1], 16); c = re.search(r'CR3=([0-9a-f]{8})', r)[1]; sp = re.search(r'ESP=([0-9a-f]{8})', r)[1]
    if 'HLT=1' in r: T['halted'] += 1; continue
    if e < 0x80000000: T['user ' + c] += 1; continue
    T['kernel in ' + c] += 1; f = nm(e); k = (f or '%08x' % (e & 0xfffff000)); C[re.sub(r'\+.*', '', k)] += 1; X.setdefault(re.sub(r'\+.*', '', k), set()).add('%x' % e)
    w = [int(v, 16) for ln in hmp('x /48xw 0x' + sp).splitlines() if ':' in ln for v in re.findall(r'0x([0-9a-f]{8})', ln.split(':', 1)[1])]
    seen = []
    for v in w:
        t = nm(v)
        if t: t = re.sub(r'\+.*', '', t)
        if t and t not in seen: seen.append(t)
    S[' < '.join([re.sub(r'\+.*', '', k)] + seen[:6])] += 1
print(dict(T.most_common()))
for k, v in C.most_common(22): print('%4d %-34s %s' % (v, k, ' '.join(sorted(X[k])[:6])))
print('---')
for k, v in S.most_common(14): print('%4d %s' % (v, k[:230]))
