#!/usr/bin/env python3
"""dups.py : functions rex_* defined in more than one source of src/shim (link errors after a merge)"""
import re,glob,collections
d=collections.defaultdict(set)
for f in glob.glob('src/shim/*.c'):
    s=re.sub(r'/\*.*?\*/','',open(f,encoding='latin1').read(),flags=re.S)
    for m in re.finditer(r'^(?:REXAPI|[A-Za-z_][\w \*]*?)\b(rex[a-z]*_\w+)\s*\(([^;{}]*)\)\s*\{',s,re.M):
        if not re.match(r'\s*static',s[s.rfind('\n',0,m.start())+1:m.end()]): d[m[1]].add(f)
for k,v in sorted(d.items()):
    if len(v)>1: print(k,*sorted(v))
