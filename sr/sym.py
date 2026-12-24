#!/usr/bin/env python3
"""sym.py DLL PDB MOD < text - replaces every MOD+offset in the text by function+delta (public symbols; follows the OMAP tables of optimised DLLs)
    sym.py DLL PDB MOD -f REGEX : offsets of the symbols matching the regular expression"""
import sys, re, subprocess, pefile, bisect, os, pickle, struct
dll, pdb, mod = sys.argv[1:4]
def msf(path):
    b = open(path, 'rb').read(); bs, _, nb, nd, _, bm = struct.unpack_from('<6I', b, 32)
    k = (nd + bs - 1) // bs; dirb = struct.unpack_from('<%dI' % k, b, bm * bs)
    d = b''.join(b[x * bs:(x + 1) * bs] for x in dirb)[:nd]; n = struct.unpack_from('<I', d)[0]
    sz = struct.unpack_from('<%dI' % n, d, 4); o = 4 + 4 * n; r = []
    for s in sz:
        s = 0 if s == 0xffffffff else s; k = (s + bs - 1) // bs; bl = struct.unpack_from('<%dI' % k, d, o); o += 4 * k
        r.append((s, bl))
    return lambda i: b''.join(b[x * bs:(x + 1) * bs] for x in r[i][1])[:r[i][0]]
c = pdb + '.syms2'
if os.path.exists(c): S, TO, FROM = pickle.load(open(c, 'rb'))
else:
    st = msf(pdb); dbi = st(3)
    h = struct.unpack_from('<iIIHHHHHHiiiiiIiiHHI', dbi)          # sizes of the substreams
    szs = struct.unpack_from('<iiiii', dbi, 24); mfc, szd, ec = struct.unpack_from('<Iii', dbi, 44)
    off = 64 + sum(szs) + ec; idx = struct.unpack_from('<%dH' % (szd // 2), dbi, off)
    get = lambda i: st(idx[i]) if i < len(idx) and idx[i] != 0xffff else b''
    sh = get(10) or get(5); sec = [struct.unpack_from('<I', sh, 40 * i + 12)[0] for i in range(len(sh) // 40)]
    pr = lambda x: [struct.unpack_from('<II', x, 8 * i) for i in range(len(x) // 8)]
    TO, FROM = pr(get(3)), pr(get(4))
    o = subprocess.run(['llvm-pdbutil', 'dump', '--publics', pdb], capture_output=True, text=True, errors='replace').stdout
    S = []; n = None
    for l in o.splitlines():
        m = re.search(r'S_PUB32.*?`(.*)`', l)
        if m: n = m[1]; continue
        m = re.search(r'addr = (\d+):(\d+)', l)
        if m and n:
            k = int(m[1]) - 1
            if k < len(sec): S.append((sec[k] + int(m[2]), n))
            n = None
    S.sort(); pickle.dump((S, TO, FROM), open(c, 'wb'))
A = [a for a, _ in S]; TA = [a for a, _ in TO]; FA = [a for a, _ in FROM]
def conv(v, T, X):
    if not X: return v
    i = bisect.bisect_right(X, v) - 1
    return T[i][1] + v - T[i][0] if i >= 0 and T[i][1] else 0
C = {}
def und(n):
    if n not in C:
        r = n
        if n.startswith('?'):
            q = subprocess.run(['llvm-undname', n], capture_output=True, text=True).stdout.strip().splitlines()
            if len(q) > 1:
                t = re.sub(r'<[^<>]*>', '<>', re.sub(r'<[^<>]*>', '<>', q[1])); m = re.search(r'([\w:~<>]+|[\w:]*operator[^(]*)\(', t); r = m[1] if m else t
        C[n] = r
    return C[n]
if len(sys.argv) > 5 and sys.argv[4] == '-f':
    for a, n in S:
        if re.search(sys.argv[5], n): print('%x (original %x) %s' % (conv(a, FROM, FA), a, n))
    sys.exit()
def f(m):
    v = conv(int(m[1], 16), TO, TA); i = bisect.bisect_right(A, v) - 1
    return '%s+%x' % (und(S[i][1]), v - S[i][0]) if v and i >= 0 else m[0]
for l in sys.stdin: sys.stdout.write(re.sub(re.escape(mod) + r'\+([0-9a-f]+)', f, l))
