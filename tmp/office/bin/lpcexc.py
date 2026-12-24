#!/usr/bin/env python3
"""lpcexc.py PID : (NT 3.1) the exception messages of a process the kernel sent to CSRSS, still in the guest's memory"""
import sys, struct, subprocess, mmap, os
VM='/home/claude/vm/office'; ram='/tmp/office/ram2.bin'; pid=int(sys.argv[1])
if not os.environ.get('KEEP'): subprocess.run(['python3','/home/claude/sr/qmp.py',VM+'/q.sock','hmp','pmemsave 0 0x18000000 "%s"'%ram],capture_output=True)
f=open(ram,'rb'); M=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
p=struct.pack('<I',pid); i=M.find(p)
while i>=0:
    if i%4==0 and i>=8:
        a=struct.unpack_from('<I',M,i-4)[0]; l=struct.unpack_from('<I',M,i-8)[0]; t=struct.unpack_from('<I',M,i+4)[0]
        if a&0xffff==7 and 0<t<4096:
            w=struct.unpack_from('<44I',M,i-8); print('pa %08x len %08x type %08x pid %d tid %d: '%(i-8,l,a,pid,t),' '.join('%08x'%x for x in w[4:40]))
    i=M.find(p,i+1)
