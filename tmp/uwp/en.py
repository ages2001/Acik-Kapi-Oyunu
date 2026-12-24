import sys,glob,struct; sys.path.insert(0,'/home/claude/wt/uwp/tools')
import mkwinrt as m
want=sys.argv[1:]
for f in glob.glob('/tmp/uwp/nu/microsoft.windows.sdk.contracts/ref/netstandard2.0/*.winmd'):
    w=m.Winmd(f); td=w.t.get(2,[])
    if not any((w.s(r[2])+'.'+w.s(r[1])) in want for r in td): continue
    con={r[1]:w.b(r[2]) for r in w.t.get(0x0B,[])}
    for i,r in enumerate(td):
        n=w.s(r[2])+'.'+w.s(r[1])
        if n not in want: continue
        a=r[4]; b=td[i+1][4] if i+1<len(td) else len(w.t[4])+1
        print(n,', '.join('%d %s'%(struct.unpack('<i',con[k<<2])[0],w.s(w.t[4][k-1][1])) for k in range(a,b) if (k<<2) in con))
