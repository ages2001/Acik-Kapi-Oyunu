#!/usr/bin/env python3
"""hive.py FILE KEY[\\SUB] [-r] : prints a key of an NT registry hive (NT 3.1's regf 1.1 and later), values and sub-keys (-r: recursive)"""
import struct, sys
H=open(sys.argv[1],'rb').read(); ver=struct.unpack_from('<II',H,20); A=8 if ver[1]<=1 else 4
def cell(o): return 4096+o+A
def nk(o):
    p=cell(o); assert H[p:p+2]==b'nk', H[p:p+2]
    fl,=struct.unpack_from('<H',H,p+2); nsub,=struct.unpack_from('<I',H,p+20); lst,=struct.unpack_from('<I',H,p+28); nval,=struct.unpack_from('<I',H,p+36); vl,=struct.unpack_from('<I',H,p+40); nl,=struct.unpack_from('<H',H,p+72)
    n=H[p+76:p+76+nl]; n=n.decode('latin1') if fl&0x20 else n.decode('utf-16le','replace')
    return dict(name=n,nsub=nsub,lst=lst,nval=nval,vl=vl)
def subs(k):
    r=[]
    if not k['nsub']: return r
    def L(o):
        p=cell(o); t=H[p:p+2]; c,=struct.unpack_from('<H',H,p+2)
        for i in range(c):
            if t==b'li': r.append(struct.unpack_from('<I',H,p+4+4*i)[0])
            elif t in (b'lf',b'lh'): r.append(struct.unpack_from('<I',H,p+4+8*i)[0])
            elif t==b'ri': L(struct.unpack_from('<I',H,p+4+4*i)[0])
    L(k['lst']); return r
def vals(k):
    r=[]
    for i in range(k['nval']):
        o,=struct.unpack_from('<I',H,cell(k['vl'])+4*i); p=cell(o); nl,dl,do,ty,fl=struct.unpack_from('<HIIIH',H,p+2)
        n=H[p+20:p+20+nl]; n=n.decode('latin1') if fl&1 else n.decode('utf-16le','replace')
        r.append((n,ty,H[p+8:p+8+(dl&0x7fffffff)] if dl&0x80000000 else H[cell(do):cell(do)+dl]))
    return r
def show(o,path,rec):
    k=nk(o); print('[%s]'%path)
    for n,t,d in vals(k): print('  %s (%d) = %s'%(n or '@',t,repr(d.decode('utf-16le','replace').rstrip('\0')) if t in (1,2,7) else hex(struct.unpack('<I',d)[0]) if t==4 and len(d)==4 else d.hex(' ',4)[:2000]))
    for s in subs(k):
        n=nk(s)['name']
        if rec: show(s,path+'\\'+n,rec)
        else: print('  <%s>'%n)
o,=struct.unpack_from('<I',H,36); path=sys.argv[2] if len(sys.argv)>2 and not sys.argv[2].startswith('-') else ''
for c in [x for x in path.split('\\') if x]:
    q=[s for s in subs(nk(o)) if nk(s)['name'].lower()==c.lower()]
    if not q: sys.exit('no key '+c)
    o=q[0]
show(o,path,'-r' in sys.argv)
