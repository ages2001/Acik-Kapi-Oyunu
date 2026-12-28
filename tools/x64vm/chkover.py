#!/usr/bin/env python3
"""chkover.py - REX64: descriptions in api/over.txt whose number of arguments is not that of the function
by the Retro Driver Consortium (initial development: ages2001), GPL-2.0"""
import re
S=__file__.rsplit('/',3)[0]+'/src/rex64/api/' if __file__.count('/')>2 else 'src/rex64/api/'; cur=None
def n(s):
    k=i=0
    while i<len(s):
        if s[i]=='{': i=s.index('}',i)
        elif s[i]=='F': i+=1
        elif s[i] in '>~': break
        elif s[i]=='-': return 0
        k+=1; i+=1
    return k
lst={}
for l in open(S+'over.txt'):
    if l[0]=='[':
        cur=l.strip()[1:-1]; lst={}
        for x in open(S+cur+'.lst'):
            p=x.split()
            if len(p)>1 and x[0]!=';': p=p[1:] if p[0][0]=='#' else p; lst[p[0]]=p[1]
        continue
    p=l.split()
    if not cur or len(p)<2 or l[0] in ';$*': continue
    if p[0] not in lst: print(cur,p[0],'not in the list'); continue
    if p[1][0]=='!' or lst[p[0]][0]=='?': continue
    if n(p[1])!=n(lst[p[0]]): print(cur,p[0],p[1],lst[p[0]])
