#!/usr/bin/env python3
"""needs.py : tools/verify_build.py, a conflict in NEEDS_REX: our text, with the names of the other side added"""
import re
p='tools/verify_build.py'; s=open(p,encoding='latin1',newline='').read()
def f(m):
    a,b=m[1],m[2]; ea=set(re.findall(r'"([\w.]+\.exe)"',a)); eb=[x for x in re.findall(r'"([\w.]+\.exe)"',b) if x not in ea]
    return a.replace('NEEDS_REX = {','NEEDS_REX = {'+''.join('"%s", '%x for x in eb),1) if 'NEEDS_REX = {' in a else a+b
s,n=re.subn(r'<<<<<<< [^\n]*\n(.*?)=======\r?\n(.*?)>>>>>>> [^\n]*\n',f,s,flags=re.S); open(p,'w',encoding='latin1',newline='').write(s); print(p,n)
