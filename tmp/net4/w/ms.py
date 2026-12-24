import sys
s=open('/home/claude/sr/thr31.py').read(); i=s.index("for p, e, m in PR:\n    if want"); s=s[:i]
sys.argv=['x','V','zzz']; exec(s)
p=[q for q,e,m in PR if q.c==0x08da2000][0]
def st(a): # message_state?
    w=[p.d(a+4*k) for k in range(24)]
    return w
for nm,lo,hi in (('57',0x12e29c,0x12e3b0),('75',0xddbe6e8,0xddbe800),('73',0xdcbff80,0xdcbffb8)):
    print('--',nm); print(' '.join('%x'%(p.d(a) or 0) for a in range(lo,hi,4)))
    seen=set()
    for a in range(lo,hi,4):
        v=p.d(a)
        if v and v>0x10000 and v not in seen and v%4==0:
            seen.add(v); b=p.r(v,0x60)
            if len(b)==0x60:
                w=struct.unpack('<24I',b)
                # SChannelHookCallInfo: iid(16), cbSize=0x20?, uCausality...
                if 0x20 in w[2:10] or 0x30 in w[2:10]: print('  at %x: %s'%(v,' '.join('%x'%x for x in w)))
