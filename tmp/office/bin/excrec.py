#!/usr/bin/env python3
"""excrec.py : exception records left in the guest's memory (KEEP=1: use the last copy)"""
import sys, struct, subprocess, mmap, os, collections
VM='/home/claude/vm/office'; ram='/tmp/office/ram2.bin'
if not os.environ.get('KEEP'): subprocess.run(['python3','/home/claude/sr/qmp.py',VM+'/q.sock','hmp','pmemsave 0 0x18000000 "%s"'%ram],capture_output=True)
f=open(ram,'rb'); M=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ); C=collections.Counter(); W=collections.defaultdict(list)
for code in (0xC0000005,0xC00000FD,0xC0000025,0xC0000026,0xC0000028,0xC0000094,0xC000001D,0xE06D7363,0x80000001,0xC0000006,0xC000008C):
    p=struct.pack('<I',code); i=M.find(p)
    while i>=0:
        if i%4==0:
            w=struct.unpack_from('<8I',M,i)
            if w[1] in(0,1,2,3,16) and (w[2]==0 or w[2]>0x1000) and 0x10000<w[3]<0xffff0000 and w[4]<=15: C[(code,w[3],w[5] if w[4] else 0,w[6] if w[4]>1 else 0)]+=1; W[(code,w[3],w[5] if w[4] else 0,w[6] if w[4]>1 else 0)].append(i)
        i=M.find(p,i+1)
for k,v in C.most_common(60): print('%3d code %08x at %08x params %08x %08x  pa %s'%((v,)+k+(' '.join('%x'%x for x in W[k][:5]),)))
