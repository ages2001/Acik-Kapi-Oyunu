"""wprof.py PROF.TXT [N]: samples of WPROF.EXE by module, and REXDX's by function"""
import sys,re,subprocess,glob,bisect,collections
src=open('/tmp/games/bin/where.py').read().split("for x in sys.argv[1:]")[0]
exec(compile(src,'where','exec'))
M=[];E=[]
for l in open(sys.argv[1]):
    a=l.split()
    if a[0]=='T': print(l.strip())
    elif a[0]=='M': M.append((int(a[1],16),int(a[2],16),a[3]))
    elif a[0]=='E': E.append((int(a[1],16),int(a[2])))
tot=sum(n for _,n in E); C=collections.Counter(); F=collections.Counter()
for e,n in E:
    for b,s,m in M:
        if b<=e<b+s:
            C[m]+=n
            if m.lower() in ('d3d9.dll','d3d8.dll','ddraw.dll','dsound.dll','dinput8.dll','dinput.dll','rxp.dll'):
                i=bisect.bisect_right([t[0] for t in T],e-b)-1; F['%s:%s'%(T[i][2],T[i][1])]+=n
            elif m.lower().startswith(('gamemod','gta','stdrt')): F['%s %x'%(m,e&~0xff)]+=n
            break
    else: C['?']+=n
for m,n in C.most_common(8): print('%5.1f %%  %s'%(100*n/tot,m))
print()
for m,n in F.most_common(int(sys.argv[2]) if len(sys.argv)>2 else 24): print('%5.1f %%  %s'%(100*n/tot,m))
