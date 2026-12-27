#!/usr/bin/env python3
"""mkxbfnames.py - the numbers compiled XAML pages (.xbf, version 2) use for the system's types and properties
by the Retro Driver Consortium (initial development: ages2001)

  python3 -I tools/mkxbfnames.py StableXbfIndexes.g.h [OUT]      (default: src/winrt/xbfnames.bin)

A page names "Windows.UI.Xaml.Controls.Grid" by a number.  Microsoft has
published the list with the sources of WinUI (github.com/microsoft/
microsoft-ui-xaml, dxaml/xcp/core/Parser/StableXbfIndexes.g.h, MIT licence);
numbers are never given twice, so the list also fits the pages of Windows 10's
own XAML.  The full names come from src/winrt/wrtmeta.bin.

The file: "XBFN", DWORD types, DWORD properties; per type a DWORD (offset of
its full name); per property a DWORD (offset of its name) and a DWORD (the
type that has it); the names.  Offsets from the begin; number 0 is unknown.
"""
import re, struct, sys
src = open(sys.argv[1]).read()
def enum(n):
    b = re.search(r'enum class ' + n + r'[^{]*\{(.*?)\n    \}', src, re.S).group(1)
    r = {int(m[2]): re.sub(r'_Deleted\d+$', '', m[1]) for m in re.finditer(r'(\w+) = (\d+)', b)}
    return [r.get(i, '') for i in range(max(r) + 1)]
T, P = enum('StableXbfTypeIndex'), enum('StableXbfPropertyIndex')
b = open('src/winrt/wrtmeta.bin', 'rb').read(); h = struct.unpack_from('<16I', b, 4)
nt, ot = h[6], h[7]; nc, oc = h[8], h[9]; nm = h[13]
name = lambda o: b[nm + o:b.index(b'\0', nm + o)].decode()
full = {}
for i in range(nt):
    n = name(struct.unpack_from('<I', b, ot + 8 * i)[0]); full.setdefault(n.split('.')[-1], []).append(n)
for i in range(nc):
    n = name(struct.unpack_from('<I', b, oc + 20 * i)[0]); full.setdefault(n.split('.')[-1], []).append(n)
fix = {'Byte': 'UInt8', 'Float': 'Single', 'Double': 'Double', 'Object': 'Object', 'String': 'String', 'Boolean': 'Boolean', 'Int32': 'Int32', 'UInt32': 'UInt32', 'Char16': 'Char16', 'Uri': 'Windows.Foundation.Uri', 'Color': 'Windows.UI.Color', 'DependencyPropertyProxy': 'Windows.UI.Xaml.DependencyProperty'}
pre = ['Windows.UI.Xaml.' + x for x in ('', 'Controls.', 'Controls.Primitives.', 'Media.', 'Media.Animation.', 'Media.Imaging.', 'Media.Media3D.', 'Shapes.', 'Documents.', 'Data.', 'Input.', 'Navigation.', 'Markup.', 'Interop.', 'Hosting.', 'Automation.', 'Automation.Peers.', 'Controls.Maps.')] + ['Windows.Foundation.', 'Windows.UI.', 'Windows.UI.Text.', 'Windows.UI.Core.', 'Windows.UI.Input.', 'Windows.System.', 'Windows.Media.Playback.', 'Windows.Media.Core.']
def find(t):
    if t in fix: return fix[t]
    c = full.get(t, [])
    for p in pre:
        if p + t in c: return p + t
    return t                                      # a type of XAML's inside; nobody makes one
names = {}; blob = bytearray(b'\0')
def put(s):
    if not s: return 0
    if s not in names: names[s] = len(blob); blob.extend(s.encode() + b'\0')
    return names[s]
ty = [put(find(t)) for t in T]; at = {t: i for i, t in enumerate(T)}; pr = []
for p in P:
    own, n = 0, p
    for k in range(len(p) - 1, 0, -1):
        if p[k] == '_' and p[:k] in at: own, n = at[p[:k]], p[k + 1:]; break
    pr.append((put(n), own))
base = 12 + 4 * len(ty) + 8 * len(pr)
o = b'XBFN' + struct.pack('<II', len(ty), len(pr)) + b''.join(struct.pack('<I', base + x) for x in ty) + b''.join(struct.pack('<II', base + a, c) for a, c in pr) + bytes(blob)
open(sys.argv[2] if len(sys.argv) > 2 else 'src/winrt/xbfnames.bin', 'wb').write(o)
print(len(ty), 'types (%d with a full name),' % sum('.' in find(t) for t in T), len(pr), 'properties,', len(o), 'bytes')
