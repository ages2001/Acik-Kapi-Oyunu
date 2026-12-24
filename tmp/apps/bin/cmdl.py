#!/usr/bin/env python3
"""cmdl.py CR3... : the command line of the process with that page directory (NT 3.1), read through QEMU's monitor.  by ages2001"""
import socket, json, sys, os, re, struct
VM=os.environ['VM']; s=socket.socket(socket.AF_UNIX); s.connect(VM+'/q.sock'); f=s.makefile('rw'); f.readline()
def cmd(c, **a):
    f.write(json.dumps({'execute':c,'arguments':a})+'\n'); f.flush()
    while 1:
        r=json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
cmd('qmp_capabilities')
def xp(p,n):
    r=cmd('human-monitor-command',**{'command-line':'xp /%dwx 0x%x'%((n+3)//4,p)})['return']; b=b''
    for l in r.splitlines():
        for w in re.findall(r'0x([0-9a-f]{8})',l.split(':',1)[1]): b+=struct.pack('<I',int(w,16))
    return b[:n]
def rd(cr3,a,n):
    o=b''
    while n>0:
        d=struct.unpack('<I',xp((cr3&~0xfff)+(a>>22)*4,4))[0]
        if not d&1: return o
        if d&0x80: p=(d&0xffc00000)|(a&0x3fffff)
        else:
            t=struct.unpack('<I',xp((d&~0xfff)+((a>>12)&0x3ff)*4,4))[0]
            if not t&1: return o
            p=(t&~0xfff)|(a&0xfff)
        k=min(n,0x1000-(a&0xfff)); o+=xp(p,k+(-k%4))[:k]; a+=k; n-=k
    return o
import time
want={int(c,16) for c in sys.argv[1:]}; peb={}; t0=time.time(); CNT={}
while time.time()-t0<float(os.environ.get('T','25')):
    r=cmd('human-monitor-command',**{'command-line':'info registers'})['return']; g=lambda k: int(re.search(k,r)[1],16)
    c=g(r'CR3=\s*([0-9a-f]+)'); cpl=g(r'CPL=(\d)')
    if g(r'HLT=(\d)'): continue
    CNT[c]=CNT.get(c,0)+1
    if cpl!=3 or c in peb or (want and c not in want): continue
    teb=g(r'FS =\s*[0-9a-f]+ ([0-9a-f]+)'); b=rd(c,teb+0x30,4)
    if len(b)==4: peb[c]=struct.unpack('<I',b)[0]
    time.sleep(.02)
N=sum(CNT.values())
for c in sorted(CNT,key=lambda c:-CNT[c]):
    t='?'
    if c in peb:
        b=rd(c,peb[c],0x20); q=b''
        if len(b)==0x20: q=rd(c,struct.unpack_from('<I',b,0x10)[0],0x50)
        if len(q)>=0x48:
            l,m,a=struct.unpack_from('<HHI',q,0x40); t=rd(c,a,min(l,4000)).decode('utf-16le','replace')
    w=[x for x in t.split() if 'type=' in x or 'node' in x.lower()]
    print('%08x %3d%% peb %08x %s'%(c,CNT[c]*100//N,peb.get(c,0),t[:int(os.environ.get('W','70'))]+(' ... '+' '.join(w)[:200] if w else '')))
