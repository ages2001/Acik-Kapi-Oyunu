#!/usr/bin/env python3
"""both.py FILE... : merge conflicts where both sides only add lines: keeps both (ours first)"""
import sys,re
for f in sys.argv[1:]:
    s=open(f,encoding='latin1',newline='').read()
    s,n=re.subn(r'<<<<<<< [^\n]*\n(.*?)=======\r?\n(.*?)>>>>>>> [^\n]*\n',lambda m:m.group(1)+m.group(2),s,flags=re.S)
    open(f,'w',encoding='latin1',newline='').write(s); print(f,n)
