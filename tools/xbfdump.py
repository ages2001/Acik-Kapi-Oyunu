#!/usr/bin/env python3
"""xbfdump.py - what a compiled XAML page (.xbf, version 2) says, step by step
by the Retro Driver Consortium (initial development: ages2001)

  python3 -I tools/xbfdump.py FILE.xbf

The steps are those src/winrt/wrtxbf.c goes through; numbers of the system's
types and properties: src/winrt/xbfnames.bin (tools/mkxbfnames.py).
"""
import os, struct, sys
NB = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../src/winrt/xbfnames.bin'), 'rb').read()
NT, NP = struct.unpack_from('<II', NB, 4)
def cs(o): return NB[o:NB.index(b'\0', o)].decode()
TY = [cs(o) for o in struct.unpack_from('<%dI' % NT, NB, 12)]
PR = [(cs(a), b) for a, b in struct.iter_unpack('<II', NB[12 + 4 * NT:12 + 4 * NT + 8 * NP])]
class X:
    def __init__(s, b):
        s.b = b; assert b[:4] == b'XBF\0'; s.v = struct.unpack_from('<II', b, 12); s.p = 20 + 48 + 64
        n = s.u4(); s.str = []
        for _ in range(n): s.str.append(s.ps()); s.p += 2
        t = lambda k: [struct.unpack('<%dI' % k, s.raw(4 * k)) for _ in range(s.u4())]
        s.asm, s.ns, s.ty, s.pr, s.xns, s.sec = t(2), t(2), t(3), t(3), t(1), t(2); s.base = s.p
    def raw(s, n): s.p += n; return s.b[s.p - n:s.p]
    def u1(s): return s.raw(1)[0]
    def u2(s): return struct.unpack('<H', s.raw(2))[0]
    def u4(s): return struct.unpack('<I', s.raw(4))[0]
    def u7(s):
        v = k = 0
        while 1:
            c = s.u1(); v |= (c & 127) << k; k += 7
            if not c & 128: return v
    def ps(s): return s.raw(2 * s.u4()).decode('utf-16le')
    def st(s): return s.str[s.u2()]
    def tn(s, i=None):
        i = s.u2() if i is None else i
        if i & 0x8000: return TY[i & 0x7FFF] if (i & 0x7FFF) < NT else '?%X' % i
        f, n, m = s.ty[i]; return (s.str[s.ns[n][1]] + '.' if not f & 2 and n < len(s.ns) else '') + s.str[m]
    def pn(s):
        i = s.u2()
        if i & 0x8000: a, o = PR[i & 0x7FFF]; return TY[o].split('.')[-1] + '.' + a
        return s.tn(s.pr[i][1]) + '.' + s.str[s.pr[i][2]]
    def con(s):
        k = s.u1()
        return {1: lambda: False, 2: lambda: True, 3: lambda: struct.unpack('<f', s.raw(4))[0], 4: lambda: struct.unpack('<i', s.raw(4))[0], 5: lambda: repr(s.st()), 6: lambda: struct.unpack('<4f', s.raw(16)),
                7: lambda: ('GridLength', ) + struct.unpack('<if', s.raw(8)), 8: lambda: '#%08X' % s.u4(), 9: lambda: repr(s.ps()), 10: lambda: "''", 11: lambda: '%s(%d)' % (s.tn(s.u2() | 0x8000).split('.')[-1], s.u4())}[k]()
    def data(s):
        sec = s.u7(); [s.u2() for _ in range(s.u7() + s.u7())]; t = s.u7(); r = 'data for part %d, kind %d' % (sec, t)
        cond = lambda: ''.join(' at %X if %s' % (s.u7(), [(s.tn(), s.st()) for _ in range(s.u7())]) for _ in range(s.u7()))
        if t in (2, 8, 11):
            for _ in range(s.u7()):
                k = s.u7(); r += '\n      setter %02X ' % k
                if t != 11 or not k & 0x40: r += s.pn() if k & 0x10 else s.st() + ' of ' + s.tn()
                r += ' = ' + s.st() if k & 4 else ' = %s' % (s.con(),) if k & 0x20 else ' at %X' % s.u7()
            if t == 11: r += cond()
        elif t in (7, 10, 12, 371):
            for _ in range(s.u7()): r += '\n      "%s"' % s.st() + (' (%s)' % s.raw(8).hex() if t == 12 else '') + ' at %X' % s.u7()
            r += '\n      also: ' + ' '.join(s.st() for _ in range(s.u7()))
            if t != 12:
                for _ in range(s.u7()): r += '\n      style for %s' % s.st() + ' at %X' % s.u7()
            if t in (10, 12):
                for _ in range(12 - t or 1): r += ''.join('\n      "%s" one of %s' % (s.st(), (s.raw(8) if t == 12 else 0) and 0 or ['%X' % s.u7() for _ in range(s.u7())]) for _ in range(s.u7()))
                r += cond()
            else:
                if t == 371: s.u7()
                r += '\n      also: ' + ' '.join(s.st() for _ in range(s.u7()))
        elif t in (6, 9, 746, 745):
            r += ' x:Load ' + s.st()
            if t in (6, 9): r += ' ' + ' '.join('%s=%s' % (s.pn(), s.con()) for _ in range(s.u7()))
            if t == 9: r += " realize=%d" % s.u7()
        else:
            l = lambda f: [f() for _ in range(s.u7())]; l(s.u7)
            r += ' states ' + ' '.join(l(lambda: (s.st(), s.u7(), s.u7(), l(s.u7), l(lambda: l(s.u7)), l(s.u7), l(s.u7), s.u7())[0])) + ' groups ' + ' '.join(l(lambda: (s.st(), s.u7(), s.u7())[0]))
            l(lambda: (s.u2(), s.u2(), s.u7())); s.u7(); l(lambda: (s.u7(), s.u7(), s.u7())); l(s.u7); s.u7(); l(s.u2)
        return r
    def dump(s, k):
        a, e = s.sec[k]; s.p = s.base + a; e += s.base; print('--- part %d (%X bytes)' % (k, e - s.p)); ind = 0
        N = {1: 'push', 2: 'pop', 8: 'add', 9: 'add-by-type', 33: 'end', 40: 'end-provide', 39: 'end-if'}
        P = {7: 'set', 32: 'set-extension', 19: 'open'}; C = {4: 'constant', 10: 'add-key', 12: 'connect', 13: 'name', 14: 'uid', 34: 'static', 35: 'theme'}; PC = {26: 'set', 27: 'set-text', 30: 'set-static', 36: 'set-theme'}
        while s.p < e:
            at = s.p - s.base - a; c = s.u1()
            if c in (2, 33, 40, 39): ind -= 1
            t = N[c] if c in N else P[c] + ' ' + s.pn() if c in P else C[c] + ' %s' % (s.con(),) if c in C else PC[c] + ' ' + s.pn() + ' = %s' % (s.con(),) if c in PC else None
            if t is None:
                if c in (3, 18): i = s.u2(); t = ('push-' if c == 18 else '') + 'namespace %s=%s' % (s.ps(), s.str[s.xns[i][0]])
                elif c == 11: t = 'class ' + s.ps()
                elif c in (20, 23): t = ('push-' if c == 20 else '') + 'new ' + s.tn()
                elif c in (21, 22, 24, 25): t = ('push-' if c < 23 else '') + 'new ' + s.tn() + ' %s' % (s.con(),)
                elif c in (28, 31): t = ('set ' if c == 28 else 'template-binding ') + s.pn() + ' = ' + s.pn()
                elif c == 29: t = 'set ' + s.pn() + ' = type ' + s.tn()
                elif c == 15: t = s.data()
                elif c == 17: t = 'template ' + s.pn() + ' part %d' % s.u7(); n = s.u7(); m = s.u7(); t += ' needs ' + ' '.join(s.st() for _ in range(n + m))
                elif c == 38: t = 'if ' + s.tn() + ' ' + s.st()
                else: print('%5X  ??? %02X' % (at, c)); return
            print('%5X %s%s' % (at, '  ' * max(ind, 0) + ' ', t))
            if c in (1, 18, 19, 20, 21, 22, 38): ind += 1
if __name__ == '__main__':
    x = X(open(sys.argv[1], 'rb').read()); print('version %d.%d, %d strings, %d types, %d properties, %d parts' % (*x.v, len(x.str), len(x.ty), len(x.pr), len(x.sec)))
    for i in range(len(x.sec)): x.dump(i)
