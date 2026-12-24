#!/usr/bin/env python3
"""gps.py : the guest's processes with their command lines and their share in the last profile (/tmp/apps/prof.json); RAM image as tdump.  by ages2001"""
import sys,os,json
from collections import Counter
src=open('/tmp/office/bin/tdump.py').read(); sys.argv=['x']; exec(src[:src.index("def where(a, m):")])
L=json.load(open('/tmp/apps/prof.json')); C=Counter(x[0] for x in L if not x[3])
for p in sorted(P,key=lambda p:-C[p.d]):
    try:
        peb=0x7ffdf000; pp=p.u32(peb+0x10); n=p.u32(pp+0x40)&0xffff; b=p.u32(pp+0x44); b=b if b>pp else b+pp; s=p.rd(b,min(n,1600)).decode('utf-16le','replace')
    except Exception as e: s='? %s'%e
    if C[p.d] or 'ode' in s: print('%08x %3d%% %s'%(p.d,C[p.d]*100//len(L),s[:60]+' ... '+' '.join(w for w in s.split() if 'type=' in w or 'sub-type' in w or 'node' in w.lower())[:200]))
