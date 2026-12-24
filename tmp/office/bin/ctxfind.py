#!/usr/bin/env python3
"""ctxfind.py EIP(hex) : contexts and trap frames with this EIP left in the guest's memory"""
import sys, struct, subprocess, mmap, os
VM='/home/claude/vm/office'; ram='/tmp/office/ram2.bin'; eip=int(sys.argv[1],16)
if not os.environ.get('KEEP'): subprocess.run(['python3','/home/claude/sr/qmp.py',VM+'/q.sock','hmp','pmemsave 0 0x18000000 "%s"'%ram],capture_output=True)
f=open(ram,'rb'); M=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ); p=struct.pack('<I',eip); i=M.find(p)
while i>=0:
    if i%4==0 and i>=0x40:
        w=struct.unpack_from('<20I',M,i-32)
        if w[9]&0xffff==0x1b: print('pa %08x: edi %08x esi %08x ebx %08x edx %08x ecx %08x eax %08x ebp %08x | eip %08x cs %x fl %08x esp %08x ss %x'%((i,)+w[1:8]+(w[8],w[9],w[10],w[11],w[12])))
        else: print('pa %08x:'%i,' '.join('%08x'%x for x in w[4:16]))
    i=M.find(p,i+1)
