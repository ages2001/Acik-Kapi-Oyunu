import os,sys
exec(open('/tmp/apps/bin/htab.py').read().split("import json")[0])
def w(a,n): return struct.unpack('<%dI'%n,K.rd(a,4*n).ljust(4*n,b'\0'))
T=0xf6b96000
for h in [int(x,16) for x in sys.argv[1:]]:
    for base in (0,-1):
        e=w(T+16*(h//4+base),4); o=e[0]&~7
        print('%x idx%+d'%(h,base),' '.join('%08x'%x for x in e))
        print('     hdr',' '.join('%08x'%x for x in w(o,12)))
