#!/usr/bin/env python3
"""cmdl.py PIDHEX: image path and command line of a process of the running guest (process parameters behind its PEB)"""
import sys,io,contextlib,struct
pid=sys.argv[1]; sys.argv=['frz.py',pid]; src=open('/tmp/games/bin/frz.py').read()
with contextlib.redirect_stdout(io.StringIO()):
    try: exec(src)
    except SystemExit: pass
u=lambda a:struct.unpack('<I',mem(a,4))[0]
peb=u(teb[0][0]+0x30); pp=u(peb+0x10); base=pp if not u(pp+8)&1 else pp
for n,o in (('directory',0x24),('image',0x38),('command',0x40)):
    l,m_,b=struct.unpack('<HHI',mem(pp+o,8)); b=b if b>0x10000 else pp+b
    print(n,repr((mem(b,l) or b'').decode('utf-16le','replace')))
