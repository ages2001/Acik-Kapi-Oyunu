import sys,os,re,struct
src=open('/home/claude/sr/thr31.py').read(); i=src.index("if not want:")
sys.argv=['x','V','WINDOW']; exec(src[:i])
for p,e,m in PR:
    if 'WINDOW' not in e.upper(): continue
    for v in range(0x100000,0x10000000,0x1000):
        if any(b<=v<b+z for b,z,_ in m): continue
        b=p.r(v,0x1000)
        if len(b)<0x1000: continue
        for x in re.finditer(rb'(\x83\x3d....\x00\x74\x05\xe8)|(\x90\x33\xc9\xe8....[\x90\xcc])',b,re.S):
            print('%08x'%(v+x.start()),b[max(0,x.start()-24):x.end()+24].hex(' '))
