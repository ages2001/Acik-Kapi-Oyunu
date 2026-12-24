# xty.py PRI NAME: type table entries of that name in its compiled pages
import sys,re
src=open('/tmp/uwp/xbfd.py').read().split("b=open(sys.argv[1]")[0]; sys.argv[1:],a=[],sys.argv[1:]; exec(src)
b=open(a[0],'rb').read()
for m in re.finditer(b'XBF\0',b):
    q=b[m.start():]
    if U('<I',q,12)[0]!=2: continue
    try: x=X(q)
    except Exception: continue
    for i,t in enumerate(x.ty):
        if x.str[t[2]]==a[1]: print(hex(m.start()),i,t,'ns',[(n,x.str[n[1]]) for n in x.ns],'xmlns',[x.str[n[0]] for n in x.xns],'asm',[x.str[n[1]] for n in x.asm][:9]); break
