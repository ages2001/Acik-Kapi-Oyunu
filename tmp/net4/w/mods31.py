import sys,os,re,struct
src=open('/home/claude/sr/thr31.py').read(); i=src.index("if not want:")
w=sys.argv[1]; sys.argv=['x','V','W']; exec(src[:i])
for p,e,m in PR:
    if w in e.upper(): print(e, ' '.join('%s=%x'%(n_,b) for b,z,n_ in m))
