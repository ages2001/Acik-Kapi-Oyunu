#!/usr/bin/env python3
"""dxcheck.py - are REXDX's method tables those of the interfaces?
by the Retro Driver Consortium (initial development: ages2001)

    tools/dxcheck.py [HEADER-DIR]       (default /usr/share/mingw-w64/include: MinGW's DirectX headers)

src/dx writes its COM objects as plain tables of functions.  A method missing,
twice, in the wrong place or with another number of arguments takes a wrong
number of bytes from the program's stack, and no compiler sees it.  This reads
the tables and the functions' prototypes from the sources and compares names
and argument counts with the headers.
"""
import re, sys, os
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); INC = sys.argv[1] if len(sys.argv) > 1 else '/usr/share/mingw-w64/include'
T = [   # source, table, header, interface, how many of its methods the table begins with (None: all)
    ('d3d8.c', 'o_vt', 'd3d8.h', 'IDirect3D8'), ('d3d8.c', 'd_vt', 'd3d8.h', 'IDirect3DDevice8'), ('d3d8.c', 's_vt', 'd3d8.h', 'IDirect3DSurface8'), ('d3d8.c', 't_vt', 'd3d8.h', 'IDirect3DTexture8'),
    ('d3d8.c', 'c_vt', 'd3d8.h', 'IDirect3DCubeTexture8'), ('d3d8.c', 'b_vt', 'd3d8.h', 'IDirect3DVertexBuffer8'), ('d3d8.c', 'b_vt', 'd3d8.h', 'IDirect3DIndexBuffer8'),
    ('ddraw.c', 'x_vt', 'ddraw.h', 'IDirectDraw7'), ('ddraw.c', 's_vt', 'ddraw.h', 'IDirectDrawSurface7'), ('ddraw.c', 'p_vt', 'ddraw.h', 'IDirectDrawPalette'), ('ddraw.c', 'c_vt', 'ddraw.h', 'IDirectDrawClipper'),
    ('ddraw.c', 'g_vt', 'ddraw.h', 'IDirectDrawGammaControl'), ('d3d7.c', 'v_vt', 'd3d.h', 'IDirect3DViewport3'), ('d3d7.c', 'l_vt', 'd3d.h', 'IDirect3DLight'), ('d3d7.c', 'b_vt', 'd3d.h', 'IDirect3DVertexBuffer7'),
    ('dinput.c', 'v_vt', 'dinput.h', 'IDirectInputDevice8A'), ('dinput.c', 'n_vt', 'dinput.h', 'IDirectInput7A'),
]
SAME = {'QI': 'QueryInterface', 'DrawPatch': None, 'PageLock': None, 'GetDesc': None, 'EnumCreatedEffects': None}      # one function for several methods, other names
STUB = re.compile(r'(No|Ok|NotTexture)(Overlay|ModeTest)?\d*$|no|none')                           # answers for methods that have nothing to do: only the arguments count
def commas(a):
    a = a.strip()
    if not a or a == 'void': return 0
    d = 0; n = 1
    for c in a:
        if c in '([': d += 1
        elif c in ')]': d -= 1
        elif c == ',' and not d: n += 1
    return n
def header(f, i):
    s = open(os.path.join(INC, f), errors='replace').read(); m = re.search(r'DECLARE_INTERFACE_?\(\s*%s\b[^{]*\{(.*?)\n\}' % i, s, re.S)
    if not m: return None
    r = []
    for x in re.finditer(r'STDMETHOD(?:_\s*\([^,()]*,\s*(\w+)\s*\)|\s*\(\s*(\w+)\s*\))\s*\(\s*THIS_?([^;]*?)\)\s*PURE', m.group(1), re.S): r.append((x.group(1) or x.group(2), 1 + commas(re.sub(r'/\*.*?\*/', '', x.group(3), flags=re.S))))
    return r
def source(f):
    s = re.sub(r'/\*.*?\*/', ' ', open(os.path.join(R, 'src/dx', f), encoding='latin-1').read(), flags=re.S)
    s = re.sub(r'\\\r?\n', ' ', s)
    mac = {m.group(1): m.group(2) for m in re.finditer(r'^#define\s+(\w+)\s+((?:V\(|\w+_?HEAD\b)[^\n]*)', s, re.M)}
    fn = {}
    for m in re.finditer(r'\b(?:WINAPI|STDMETHODCALLTYPE)\s+(\w+)\s*\(([^{;]*?)\)\s*[{;]', s): fn.setdefault(m.group(1), commas(m.group(2)))
    for m in re.finditer(r'^\s*(?:DSAPI|static \w+ WINAPI)\s+(\w+)\s*\(([^{;]*?)\)', s, re.M): fn.setdefault(m.group(1), commas(m.group(2)))
    tab = {}
    for m in re.finditer(r'\*const (\w+_vt)\[[^\]]*\]\s*=\s*\{(.*?)\};', s, re.S):
        t = m.group(2)
        for _ in range(4): t = re.sub(r'\b(\w+)\b(?!\s*\()', lambda x: mac.get(x.group(1), x.group(1)), t)
        tab[m.group(1)] = re.findall(r'V\(\s*(\w+)\s*\)', t)
    return tab, fn
bad = 0; seen = 0; src = {}
for f, t, h, i in T:
    if f not in src: src[f] = source(f)
    tab, fn = src[f]; want = header(h, i)
    if want is None: print('%s: not in %s' % (i, h)); continue
    have = tab.get(t)
    if have is None: print('%s: no table %s in %s' % (i, t, f)); bad += 1; continue
    e = []
    if len(have) != len(want): e.append('%d methods, the interface has %d' % (len(have), len(want)))
    for k, (n, (w, a)) in enumerate(zip(have, want)):
        s = re.sub(r'^[a-z]\d?_', '', n); s = SAME.get(s, s)
        if s and s.lower() != w.lower() and not STUB.match(s) and w.lower() not in s.lower() and s.lower() not in w.lower(): e.append('%d %s where %s belongs' % (k, n, w))
        if n in fn and fn[n] != a: e.append('%d %s takes %d arguments, %s has %d' % (k, n, fn[n], w, a))
        elif n not in fn and k > 2: e.append('%d %s: prototype not found' % (k, n))                  # (the first three come from a macro)
    seen += 1; bad += len(e)
    print('%-26s %-5s %3d methods %s' % (i, t, len(have), 'as in ' + h if not e else '- ' + '; '.join(e[:12])))
print('dxcheck: %d tables, %d difference(s)' % (seen, bad)); sys.exit(bad != 0)
