#!/usr/bin/env python3
"""ours.py FILE... : in every conflict of the files our side stands (the branch merged into)"""
import sys,re
for f in sys.argv[1:]:
    s=open(f,encoding='latin1',newline='').read()
    s,n=re.subn(r'<<<<<<< [^\n]*\n(.*?)=======\r?\n(.*?)>>>>>>> [^\n]*\n',lambda m:m.group(1),s,flags=re.S)
    open(f,'w',encoding='latin1',newline='').write(s); print(f,n)
