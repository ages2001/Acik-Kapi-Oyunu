#!/usr/bin/env python3
"""probes.py : (in a worktree with a conflict in build.sh's list of console probes) puts the other side's new names, with their import libraries, into src/test/probes.lst; build.sh keeps our side"""
import re
p='build/build.sh'; s=open(p).read(); q='src/test/probes.lst'; L=open(q).read().split('\n')
have=[x.split()[0] for x in L if x and not x.startswith('#')]; add=[]
def f(m):
    o=m.group(2); mm=re.search(r'for t in ([a-z0-9 _]+?); do',o)
    if not mm: return m.group(0)
    lib={}
    for c in re.finditer(r'(\{[^}]*\}|\[ \$t = \w+ \]) && cl="([^"]*)"',o):
        for t in re.findall(r'\$t = (\w+)',c.group(1)): lib[t]=c.group(2).replace('library ','')
    for x in mm.group(1).split():
        if x not in have: add.append((x+' '+lib.get(x,'')).strip())
    return m.group(1)
s=re.sub(r'<<<<<<< [^\n]*\n(.*?)=======\n(.*?)>>>>>>> [^\n]*\n',f,s,flags=re.S)
open(p,'w').write(s)
if add: open(q,'a').write('\n'.join(add)+'\n')
print('new probes:',add,'conflicts left:',s.count('<<<<<<<'))
