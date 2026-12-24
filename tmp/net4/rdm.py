import sys,io,contextlib
a=sys.argv; sys.argv=['x','/tmp/net4/n.mem','384',a[1]]; g={}
with contextlib.redirect_stdout(io.StringIO()): exec(open('/tmp/wpf/fthr31.py').read(),g)
v,c=g['proc'](g['P'][int(a[1])][0][2])
for x in a[2:]:
    p,_,n=x.partition(':'); n=int(n or '4',0); p=int(p,16); b=g['rd'](p,n,c); print('%08x'%p,' '.join('%08x'%int.from_bytes(b[i:i+4],'little') for i in range(0,len(b),4)))
if len(a)==2:
    for b,z,n in g['mods'](c): print('%08x %06x %s'%(b,z,n))
