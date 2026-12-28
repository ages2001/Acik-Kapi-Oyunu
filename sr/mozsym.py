"""mozsym.py MODULE.pdb ID SYM RVA... : function and source line of addresses, from Mozilla's symbol server (streamed, nothing is kept)"""
import sys,subprocess,bisect
pdb,i,sy=sys.argv[1:4]; A=sorted(int(x,16) for x in sys.argv[4:]); files={}; org={}; out={a:[None,[],[]] for a in A}
p=subprocess.Popen(['curl','-sL','--compressed','-m','280','https://symbols.mozilla.org/%s/%s/%s'%(pdb,i,sy)],stdout=subprocess.PIPE)
cur=None
for l in p.stdout:
    if l.startswith(b'FILE '): _,n,f=l.split(b' ',2); files[int(n)]=f.strip().decode(); continue
    if l.startswith(b'INLINE_ORIGIN'): _,n,f=l.split(b' ',2); org[int(n)]=f.strip().decode(); continue
    if l.startswith(b'FUNC'):
        t=l.split(b' ',5 if b'FUNC m' in l else 4)[1:]
        if t[0]==b'm': t=t[1:]
        s=int(t[0],16); z=int(t[1],16); k=bisect.bisect_left(A,s); cur=[a for a in A[k:k+8] if a<s+z]
        for a in cur: out[a][0]=(t[3].strip().decode(),a-s)
        continue
    if not cur: continue
    if l.startswith(b'INLINE '):
        t=l.split(); lv,line,cf,o=int(t[1]),int(t[2]),int(t[3]),int(t[4]); r=[int(x,16) for x in t[5:]]
        for a in cur:
            if any(r[j]<=a<r[j]+r[j+1] for j in range(0,len(r)-1,2)): out[a][1].append((lv,org.get(o),files.get(cf),line))
    elif l[:1] in b'0123456789abcdef':
        t=l.split()
        if len(t)==4:
            s,z=int(t[0],16),int(t[1],16)
            for a in cur:
                if s<=a<s+z: out[a][2]=(files.get(int(t[3])),int(t[2]))
for a in A:
    f,inl,ln=out[a]; print('%x'%a,f[0]+'+%x'%f[1] if f else '?', ln and '%s:%d'%((ln[0] or '?').split(':')[-2] if ':' in (ln[0] or '') else ln[0],ln[1]))
    for x in inl: print('      inlined',x[0],x[1],'called at',(x[2] or '').split(':')[-2] if x[2] and ':' in x[2] else x[2],x[3])
