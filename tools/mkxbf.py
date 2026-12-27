#!/usr/bin/env python3
"""mkxbf.py - compiles a XAML page into .xbf (version 2.1), for the test programs
by the Retro Driver Consortium (initial development: ages2001)

  python3 -I tools/mkxbf.py PAGE.xaml OUT.xbf [CONNECT.h]

Visual Studio's compiler needs Visual Studio; this one does what the test
programs in src/test/uwp use, with the steps the real one writes (seen with
tools/xbfdump.py in Microsoft's own pages): elements, attributes, attached
properties, property elements, {StaticResource} and {ThemeResource}, resources
(more than one: in a part of their own), styles with setters, templates.
CONNECT.h gets the numbers of the elements with x:Name or an event handler, in
the order of the file: "#define ID_name 1".
"""
import os, re, struct, sys, xml.etree.ElementTree as ET
H = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, H)
import xbfdump as D
P = 'http://schemas.microsoft.com/winfx/2006/xaml/presentation'; X = 'http://schemas.microsoft.com/winfx/2006/xaml'
B = open(os.path.join(H, '../src/winrt/wrtmeta.bin'), 'rb').read(); h = struct.unpack_from('<16I', B, 4)
nm = lambda o: B[h[13] + o:B.index(b'\0', h[13] + o)].decode()
CL = {}; names = []
for i in range(h[8]): n, base = struct.unpack_from('<IH', B, h[9] + 20 * i); names.append(nm(n)); CL[names[-1]] = base
BASE = {n: names[b] if b != 0xFFFF else None for n, b in CL.items()}
TID = {}
for i, n in enumerate(D.TY): TID.setdefault(n, i)
SHORT = {}
for n in D.TY: SHORT.setdefault(n.split('.')[-1], n)
PID = {(D.TY[o].split('.')[-1], n): i for i, (n, o) in enumerate(D.PR) if n}
ENUM = {'HorizontalAlignment': 'Left Center Right Stretch', 'VerticalAlignment': 'Top Center Bottom Stretch', 'HorizontalContentAlignment': 'Left Center Right Stretch', 'VerticalContentAlignment': 'Top Center Bottom Stretch', 'Visibility': 'Visible Collapsed', 'Orientation': 'Vertical Horizontal', 'TextWrapping': '- NoWrap Wrap WrapWholeWords', 'TextAlignment': 'Center Left Right Justify', 'Stretch': 'None Fill Uniform UniformToFill', 'RequestedTheme': 'Default Light Dark', 'FontStyle': 'Normal Oblique Italic'}
CONTENT = [('Panel', 'Children', 1), ('ContentControl', 'Content', 0), ('UserControl', 'Content', 0), ('Border', 'Child', 0), ('Viewbox', 'Child', 0), ('TextBlock', 'Inlines', 1), ('ItemsControl', 'Items', 1), ('Style', 'Setters', 1), ('Setter', 'Value', 0), ('SolidColorBrush', 'Color', 0), ('LinearGradientBrush', 'GradientStops', 1)]
LIT = {'String', 'Double', 'Int32', 'Boolean'}
EVENT = re.compile(r'^(Click|Loaded|Unloaded|Tapped|DoubleTapped|RightTapped|SizeChanged|KeyDown|KeyUp|TextChanged|Checked|Unchecked|Toggled|SelectionChanged|ValueChanged|Pointer\w+|GotFocus|LostFocus|Navigated)$')
class C:
    def __init__(s, root): s.s = ['']; s.parts = [bytearray()]; s.ty = []; s.ns = []; s.xns = []; s.con = []; s.root = root; s.pre = {}
    def st(s, t):
        if t not in s.s: s.s.append(t)
        return s.s.index(t)
    def chain(s, t):
        while t: yield t.split('.')[-1]; t = BASE.get(t)
    def type(s, tag):
        u, n = tag[1:].split('}')
        if u == X: return n, TID[n] | 0x8000
        if u == P: return SHORT[n], TID[SHORT[n]] | 0x8000
        ns = u.replace('using:', '')
        if ns not in s.ns: s.ns.append(ns)
        k = (s.ns.index(ns), n)
        if k not in s.ty: s.ty.append(k)
        return ns + '.' + n, s.ty.index(k)
    def prop(s, t, p):
        if '.' in p: o, p = p.split('.'); t = SHORT[o]
        for c in (*s.chain(t if t in BASE else 'Windows.UI.Xaml.Controls.UserControl'), 'UserControl', 'ContentControl'):
            if (c, p) in PID: return PID[c, p] | 0x8000
        raise SystemExit('%s has no property %s' % (t, p))
    u2 = staticmethod(lambda v: struct.pack('<H', v))
    @staticmethod
    def u7(v):
        r = b''
        while v > 127: r += bytes([v & 127 | 128]); v >>= 7
        return r + bytes([v])
    def ps(s, t): return struct.pack('<I', len(t)) + t.encode('utf-16le')
    def con_s(s, t): return b'\5' + s.u2(s.st(t)) if t else b'\12'
    def const(s, p, v):                                 # the kinds the real compiler picks: (text to be converted?, bytes)
        p = p.split('.')[-1]
        if p in ENUM: return 0, b'\13\0\0' + struct.pack('<I', ENUM[p].split().index(v))
        if v in ('True', 'False'): return 0, bytes([1 + (v == 'True')])
        if p in ('Margin', 'Padding', 'BorderThickness', 'CornerRadius'):
            q = [float(x) for x in v.split(',')]; q = q * 4 if len(q) == 1 else q * 2 if len(q) == 2 else q
            return 0, b'\6' + struct.pack('<4f', *q)
        if re.fullmatch(r'#[0-9A-Fa-f]{8}', v): return 0, b'\10' + struct.pack('<I', int(v[1:], 16))
        if re.fullmatch(r'-?[\d.]+', v) and p not in ('Text', 'Content', 'Tag', 'Value'): return 0, b'\3' + struct.pack('<f', float(v))
        return 1, s.con_s(v)
    def attrs(s, e, t, o):
        ev = [a for a in e.attrib if EVENT.match(a)]; name = e.get('{%s}Name' % X) or e.get('Name'); key = '{%s}' % X
        if name or ev: s.con.append(name or 'e%d' % (len(s.con) + 1)); o += b'\14\4' + struct.pack('<i', len(s.con))
        if name: o += b'\15' + s.con_s(name)
        if e.get(key + 'Uid'): o += b'\16' + s.con_s(e.get(key + 'Uid'))
        for a, v in e.attrib.items():
            if a.startswith('{') or a in ev or a == 'Name': continue
            p = s.prop(t, a); m = re.fullmatch(r'\{(StaticResource|ThemeResource)\s+(\S+)\}', v)
            if m: o += bytes([30 if m[1] == 'StaticResource' else 36]) + s.u2(p) + s.con_s(m[2])
            elif a == 'TargetType': o += b'\35' + s.u2(p) + s.u2(TID[SHORT[v]] | 0x8000)
            elif t.endswith('.Setter') and a == 'Property': o += b'\34' + s.u2(p) + s.u2(s.prop(s.target, v))
            else: c, b = s.const(e.get('Property', a) if a == 'Value' else a, v); o += bytes([26 + c]) + s.u2(p) + b
    def resources(s, es, o):
        if len(es) == 1: s.elem(es[0], o); o += b'\12' + s.con_s(es[0].get('{%s}Key' % X)) if es[0].get('{%s}Key' % X) else b'\11'; return
        k = len(s.parts); s.parts.append(bytearray()); part = bytearray(); at = []
        for e in es: at.append((e.get('{%s}Key' % X), len(part), e)); s.elem(e, part)
        s.parts[k] = part; keyed = [a for a in at if a[0]]; styles = [a for a in at if not a[0]]
        o += b'\17' + s.u7(k) + b'\0\0' + s.u7(7) + s.u7(len(keyed)) + b''.join(s.u2(s.st(a[0])) + s.u7(a[1]) for a in keyed) + b'\0' + s.u7(len(styles)) + b''.join(s.u2(s.st(SHORT[a[2].get('TargetType')])) + s.u7(a[1]) for a in styles)
        o += s.u7(len(styles)) + b''.join(s.u2(s.st(SHORT[a[2].get('TargetType')])) for a in styles)
    def style(s, es, o):
        k = len(s.parts); s.parts.append(bytearray()); part = bytearray(); r = b''
        for e in es:
            p = s.prop(s.target, e.get('Property')); v = e.get('Value'); m = v and re.fullmatch(r'\{(StaticResource|ThemeResource)\s+(\S+)\}', v); val = PID['Setter', 'Value'] | 0x8000
            if m: r += bytes([0x12 if m[1] == 'ThemeResource' else 0x11]) + s.u2(p) + s.u7(len(part)); part += bytes([30 if m[1] == 'StaticResource' else 36]) + s.u2(val) + s.con_s(m[2])
            elif v is not None: r += b'\x30' + s.u2(p) + s.const(e.get('Property'), v)[1]
            else: r += b'\x18' + s.u2(p) + s.u7(len(part)); s.elem(list(e)[0][0], part)
        s.parts[k] = part; o += b'\17' + s.u7(k) + b'\0\0' + s.u7(8) + s.u7(len(es)) + r
    def body(s, e, t, o):
        tx = (e.text or '').strip(); kids = []
        for k in e:
            u, n = k.tag[1:].split('}')
            if '.' not in n: kids.append(k); continue
            p = s.prop(t, n); short = n.split('.')[-1]; items = list(k)
            if short == 'Resources' and not (len(items) == 1 and items[0].tag == '{%s}ResourceDictionary' % P): o += b'\23' + s.u2(p); s.resources(items, o); o += b'\2'
            elif short in ('RowDefinitions', 'ColumnDefinitions', 'MergedDictionaries', 'Children', 'Items', 'GradientStops', 'Setters'):
                o += b'\23' + s.u2(p)
                for i in items: s.elem(i, o); o += b'\10'
                o += b'\2'
            else: s.elem(items[0], o); o += b'\7' + s.u2(p)
        if t.endswith('.Style'): s.style(kids, o); return
        if t.endswith('.ResourceDictionary'): s.resources(kids, o) if kids else None; return
        if t.endswith('Template') and kids: k = len(s.parts); s.parts.append(bytearray()); q = bytearray(); s.elem(kids[0], q); s.parts[k] = q; o += b'\21' + s.u2(PID['FrameworkTemplate', 'Template'] | 0x8000) + s.u7(k) + b'\0\0'; return
        if not kids and not tx: return
        ch = [*s.chain(t if t in BASE else 'Windows.UI.Xaml.Controls.' + ('Page' if e is s.root else 'UserControl'))]
        for c, p, many in CONTENT:
            if c in ch: break
        else: raise SystemExit('%s takes no content' % t)
        pid = PID[c, p] | 0x8000
        if many:
            o += b'\23' + s.u2(pid)
            if tx: o += b'\4' + s.con_s(tx) + b'\10'
            for k in kids: s.elem(k, o); o += b'\10'; tail = (k.tail or '').strip(); o += b'\4' + s.con_s(tail) + b'\10' if tail else b''
            o += b'\2'
        elif kids: s.elem(kids[0], o); o += b'\7' + s.u2(pid)
        else: c, b = s.const(p, tx); o += bytes([26 + c]) + s.u2(pid) + b
    def elem(s, e, o):
        t, i = s.type(e.tag); was = getattr(s, 'target', None)
        if t in LIT: o += b'\25' + s.u2(i) + s.con_s((e.text or '').strip()) + b'\41'; return
        if e.get('TargetType'): s.target = SHORT[e.get('TargetType')]
        o += b'\24' + s.u2(i); s.attrs(e, t, o); s.body(e, t, o); o += b'\41'; s.target = was
    def page(s, src):
        o = s.parts[0]; first = 1
        for pre, u in re.findall(r'xmlns(?::(\w+))?="([^"]*)"', src): s.xns.append(s.st(u)); o += bytes([18 if first else 3]) + s.u2(len(s.xns) - 1) + s.ps(pre); first = 0
        k = s.root.get('{%s}Class' % X)
        if k: o += b'\13' + s.ps(k)
        t, i = s.type(s.root.tag); o += b'\27' + s.u2(i); s.attrs(s.root, t, o); s.body(s.root, t, o); o += b'\41'
    def file(s):
        nsi = [s.st(n) for n in s.ns]; tyi = [(a, s.st(b)) for a, b in s.ty]; asm = s.st('Program')
        t = [struct.pack('<I', len(s.s)) + b''.join(s.ps(x) + b'\0\0' for x in s.s), struct.pack('<III', 1, 2, asm), struct.pack('<I', len(nsi)) + b''.join(struct.pack('<II', 0, x) for x in nsi), struct.pack('<I', len(tyi)) + b''.join(struct.pack('<III', 0, a, b) for a, b in tyi), struct.pack('<I', 0), struct.pack('<I', len(s.xns)) + b''.join(struct.pack('<I', x) for x in s.xns)]
        at, off = 132, []
        for x in t: off.append(at); at += len(x)
        sec, b = struct.pack('<I', len(s.parts)), b''
        for q in s.parts: sec += struct.pack('<II', len(b), len(b) + len(q)); b += bytes(q)
        return b'XBF\0' + struct.pack('<IIII6Q', at, len(sec) + len(b), 2, 1, *off) + b'\0' * 64 + b''.join(t) + sec + b
src = open(sys.argv[1], encoding='utf-8').read(); c = C(ET.fromstring(src)); c.page(src); open(sys.argv[2], 'wb').write(c.file())
if len(sys.argv) > 3: open(sys.argv[3], 'w').write('/* made by tools/mkxbf.py from %s */\n' % os.path.basename(sys.argv[1]) + ''.join('#define ID_%s %d\n' % (n, i + 1) for i, n in enumerate(c.con)))
