#!/usr/bin/env python3
"""privscan.py FILE.sys : privileged and segment-relative instructions of a driver, with their addresses"""
import sys, struct, collections
from capstone import *
d=open(sys.argv[1],'rb').read(); pe=struct.unpack_from('<I',d,0x3c)[0]; n=struct.unpack_from('<H',d,pe+6)[0]; osz=struct.unpack_from('<H',d,pe+20)[0]; base=struct.unpack_from('<I',d,pe+0x34)[0]
md=Cs(CS_ARCH_X86,CS_MODE_32); md.skipdata=True
priv={'sidt','lidt','sgdt','lgdt','str','ltr','sldt','lldt','rdmsr','wrmsr','invlpg','clts','hlt','wbinvd','cli','sti','vmxon','vmlaunch','vmresume','vmread','vmwrite','vmcall','vmclear','vmptrld','iretd','iret','sysenter','sysexit','cpuid','rdtsc','lar','lsl','verr','verw','int','smsw','lmsw'}
c=collections.defaultdict(list)
for i in range(n):
    o=pe+24+osz+40*i; name=d[o:o+8].rstrip(b'\0').decode(); vs,va,rs,p=struct.unpack_from('<IIII',d,o+8); fl=struct.unpack_from('<I',d,o+36)[0]
    if not fl&0x20000000: continue
    for ins in md.disasm(d[p:p+rs],base+va):
        s=ins.op_str
        if ins.mnemonic in priv or 'cr' in s and ins.mnemonic=='mov' and any(x in s for x in('cr0','cr2','cr3','cr4')) or 'fs:' in s or 'gs:' in s or any(x in s.split(', ') for x in('fs','gs','ss','ds','es','cs')) and ins.mnemonic in('mov','pop','push') or ins.mnemonic=='mov' and 'dr7' in s:
            c[ins.mnemonic+' '+(s if ins.mnemonic in('mov','int') or 'fs' in s else '')].append(ins.address)
for k,v in sorted(c.items(), key=lambda t:-len(t[1]))[:70]: print(len(v),k,' '.join('%x'%a for a in v[:6]))
