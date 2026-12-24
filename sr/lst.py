#!/usr/bin/env python3
"""lst.py FILE... : a conflict in a plain list (one name a line): both sides' lines, ours first, none twice"""
import sys,re
for p in sys.argv[1:]:
    s=open(p,newline='').read(); nl='\r\n' if '\r\n' in s else '\n'
    out=[]; seen=set(); side=0
    for l in s.split(nl):
        if l.startswith('<<<<<<< '): side=1; continue
        if side and l.startswith('======='): side=2; continue
        if side and l.startswith('>>>>>>> '): side=0; continue
        k=l.strip()
        if side and k in seen: continue
        if k and not k.startswith('#'): seen.add(k)
        out.append(l)
    open(p,'w',newline='').write(nl.join(out)); print(p,len(out))
