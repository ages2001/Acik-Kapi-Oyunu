#!/usr/bin/env python3
"""allcmd.py [W] : the command lines of all processes of the NT 3.1 guest, idle ones too (RAM image as tdump, MEM=...).  by ages2001"""
import sys,os
src=open('/tmp/office/bin/tdump.py').read(); W=int(sys.argv[1]) if len(sys.argv)>1 else 300; sys.argv=['x']; exec(src[:src.index("def where(a, m):")])
for p in P:
    for peb in (0x7ffef000,0x7ffdf000,0x7fffe000):
        pp=p.u32(peb+0x10); q=p.rd(pp,0x80) if pp else b''
        if len(q)<0x48: continue
        n=struct.unpack_from('<H',q,0x40)[0]; a=struct.unpack_from('<I',q,0x44)[0]; s=p.rd(a if a>pp else a+pp,min(n,4000)).decode('utf-16le','replace')
        print('%08x console %x flags %x %s'%(p.d,struct.unpack_from('<I',q,0x10)[0],struct.unpack_from('<I',q,8)[0],s[:W])); break
