#!/usr/bin/env python3
"""prof.py SECS [HZ] : where the guest's processor is, sampled through QEMU's monitor (one connection); by process (cr3) and place.
Kernel places in 256-byte steps, user places by module when /tmp/apps/mods.json (tdump's module lists) has them.  by ages2001"""
import socket, json, sys, time, os, re
from collections import Counter
VM=os.environ['VM']; s=socket.socket(socket.AF_UNIX); s.connect(VM+'/q.sock'); f=s.makefile('rw'); f.readline()
def cmd(c, **a):
    f.write(json.dumps({'execute':c,'arguments':a})+'\n'); f.flush()
    while 1:
        r=json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
cmd('qmp_capabilities'); t0=time.time(); hz=float(sys.argv[2]) if len(sys.argv)>2 else 20; L=[]
while time.time()-t0<float(sys.argv[1]):
    r=cmd('human-monitor-command', **{'command-line':'info registers'})['return']
    g=lambda k: re.search(k+r'=\s*([0-9a-fA-F]+)',r)
    L.append((int(g('CR3')[1],16),int(g('EIP')[1],16),int(g('CPL')[1]),int(g('HLT')[1]))); time.sleep(1/hz)
json.dump(L,open(os.environ.get('OUT','/tmp/apps/prof.json'),'w')); n=len(L); print(n,'samples; idle (HLT)',sum(1 for x in L if x[3])*100//n,'%')
for c,k in Counter(x[0] for x in L if not x[3]).most_common(8):
    P=[x for x in L if x[0]==c and not x[3]]; print('cr3 %08x: %d%%, kernel %d%% of it'%(c,k*100//n,sum(1 for x in P if x[1]>>31)*100//len(P)))
    for (e,z) in Counter((x[1]>>16)<<16 for x in P).most_common(8): print('     %08x %d'%(e,z))
