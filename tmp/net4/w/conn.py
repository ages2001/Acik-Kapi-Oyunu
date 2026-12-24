import sys
A=sys.argv[1:]
s=open('/home/claude/sr/thr31.py').read(); i=s.index("for p, e, m in PR:\n    if want"); s=s[:i]
sys.argv=['x','V','zzz']; exec(s)
def z(p,a):
    b=p.r(a,80) if a else b''; return b.split(b'\0')[0]
for spec in A:
    cr3,ad=spec.split(':'); p=[q for q,e,m in PR if q.c==int(cr3,16)][0]; a=int(ad,16)
    w=[p.d(a+4*k) for k in range(48)]
    print(spec,'ref',w[0],'server',w[1],'addr',z(p,w[3]),'endpoint',z(p,w[4])); print('   ',' '.join('%x'%(x or 0) for x in w))
