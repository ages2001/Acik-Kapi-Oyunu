#!/usr/bin/env python3
"""ms.py MAP|shim|core OFF... : the function of an Open Watcom map file at image offset OFF (hex); the image base is taken from the DLL"""
import re, sys, pefile
R = '/home/claude/wt/nt/'
m = {'shim': ('build/obj/REXSHIM.map', 'bin/x86/REXSHIM.dll'), 'core': ('build/obj/REXCORE.map', 'bin/x86/REXCORE.dll'), 'ldr': ('build/obj/REXLDR.map', 'bin/x86/REXLDR.exe')}[sys.argv[1]]
base = pefile.PE(R + m[1], fast_load=True).OPTIONAL_HEADER.ImageBase
syms = []
for l in open(R + m[0], encoding='latin1'):
    g = re.match(r'^([0-9a-f]{8})[+*]?\s+(\S.*)$', l)
    if g and int(g[1], 16) >= base: syms.append((int(g[1], 16), g[2].strip()))
syms.sort()
for x in sys.argv[2:]:
    v = int(x, 16) + base; best = None
    for a, nm in syms:
        if a <= v: best = (a, nm)
        else: break
    print(x, '%s+%x' % (best[1], v - best[0]) if best else '?')
