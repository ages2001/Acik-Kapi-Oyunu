s=open('/home/claude/sr/thr31.py').read()
i=s.index("if not want:"); s=s[:i]
import sys; sys.argv=['x','V']; exec(s)
p,e,m=PR[4]; print(e,[(hex(a),hex(b),c) for a,b,c in m[:8]])
h=p.d(0x7FFEF00C)+0xc; e=p.d(h)
for _ in range(3): print(' '.join('%08x'%(p.d(e+4*k) or 0) for k in range(16))); e=p.d(e)
