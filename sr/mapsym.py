#!/usr/bin/env python3
"""mapsym.py MODULE ADDRESS... : name of the function at an address of a REX DLL at its own base (build/obj/MODULE.map of the current folder)"""
import re, sys, bisect
L = []
for l in open('build/obj/%s.map' % sys.argv[1], errors='replace'):
    m = re.match(r'([0-9a-f]{8})[*+s ]*\s+(\S+)', l)
    if m: L.append((int(m.group(1), 16), m.group(2)))
L.sort()
for a in sys.argv[2:]:
    v = int(a, 16); i = bisect.bisect_right(L, (v, '~')) - 1
    print(a, L[i][1] + '+%x' % (v - L[i][0]) if i >= 0 else '?')
