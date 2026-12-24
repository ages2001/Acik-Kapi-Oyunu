import sys,os,re,struct
src=open('/home/claude/sr/thr31.py').read(); i=src.index("if not want:")
sys.argv=['x','V','WINDOW']; exec(src[:i])
for p,e,m in PR:
    if 'WINDOW' not in e.upper(): continue
    a,n_=(int(x,16) for x in os.environ['RNG'].split(':')); open('/tmp/net4/w/dump.bin','wb').write(p.r(a,n_)); print(hex(a),len(p.r(a,n_)))
