#!/usr/bin/env python3
"""deadproc.py CR3 : (NT 3.1) the process object of a process that is gone, by its page directory; its ExitStatus"""
import sys, struct, subprocess, mmap, os
VM='/home/claude/vm/office'; ram='/tmp/office/ram2.bin'
if not os.environ.get('KEEP'): subprocess.run(['python3','/home/claude/sr/qmp.py',VM+'/q.sock','hmp','pmemsave 0 0x18000000 "%s"'%ram],capture_output=True)
f=open(ram,'rb'); M=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
def hits(v):
    b=struct.pack('<I',v); i=M.find(b); r=[]
    while i>=0:
        if i%4==0: r.append(i)
        i=M.find(b,i+1)
    return r
live=[int(x,16) for x in sys.argv[2:]]
for c in live+[int(sys.argv[1],16)]:
    print('CR3 %08x'%c)
    for a in hits(c)[:60]:
        w=struct.unpack_from('<80I',M,max(0,a-0x40))
        k=[j for j in range(80) if w[j]==0x103]
        # a dispatcher header of a process object: type 3 at the start of KPROCESS
        for back in range(0x10,0x40,4):
            h=struct.unpack_from('<I',M,a-back)[0]
            if h&0xff==3 and (h>>16)&0xff<0x80 and (h>>16)&0xff>0x10: print('  pa %08x  header at -%x = %08x  0x103 at %s'%(a,back,h,['+%x'%(4*j-0x40) for j in k])); print('   ',' '.join('%08x'%x for x in w[12:60])); break
