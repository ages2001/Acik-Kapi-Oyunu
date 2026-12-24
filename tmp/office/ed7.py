p='/tmp/office/bin/ic.py'
s=open(p).read()
a=s.index("def exps(f):"); b=s.index("sh = exps(")
s=s[:a]+'''def exps(f):                                     # (own reader: pefile stops at a few thousand ordinals)
    import struct
    d = open(f, 'rb').read(); s = set()
    try:
        e = struct.unpack_from('<I', d, 0x3c)[0]; o = e + 24; ns = struct.unpack_from('<H', d, e + 6)[0]; so = struct.unpack_from('<H', d, e + 20)[0]
        S = [struct.unpack_from('<8sIIII', d, o + so + 40 * i) for i in range(ns)]
        def off(r):
            for n, vs, va, rs, rp in S:
                if va <= r < va + max(vs, rs): return rp + r - va
            return r
        x = struct.unpack_from('<I', d, o + (96 if struct.unpack_from('<H', d, o)[0] == 0x10b else 112))[0]
        if not x: return s
        base, nf, nn, af, an, ao = struct.unpack_from('<IIIIII', d, off(x) + 16); fo = off(af)
        for i in range(nf):
            if struct.unpack_from('<I', d, fo + 4 * i)[0]: s.add('#%d' % (base + i))
        for i in range(nn):
            q = off(struct.unpack_from('<I', d, off(an) + 4 * i)[0]); s.add(d[q:d.index(b'\\0', q)].decode('latin1'))
    except struct.error: pass
    return s
'''+s[b:]
# files with an installer's suffix count under their own name
s=s.replace("given = {os.path.basename(a).lower(): a for a in sys.argv[1:] if not a.startswith('-')}","given = {re.sub(r'(_\\d+)+$', '', os.path.basename(a).lower()): a for a in sys.argv[1:] if not a.startswith('-') and os.path.exists(a)}")
s=s.replace("for f in [a for a in sys.argv[1:] if not a.startswith('-')]:","for f in [a for a in sys.argv[1:] if not a.startswith('-') and os.path.exists(a)]:")
open(p,'w').write(s)
