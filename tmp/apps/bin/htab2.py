import os
exec(open('/tmp/apps/bin/htab.py').read().split("import json")[0])
import sys
def w(a,n): return struct.unpack('<%dI'%n,K.rd(a,4*n).ljust(4*n,b'\0'))
for a in sys.argv[1:]:
    a=int(a,16); v=w(a,16); print('%08x: '%a+' '.join('%08x'%x for x in v))
a=0xf6bc3548; v=struct.unpack('<40I',K.rd(a,160).ljust(160,b'\0')); print(' '.join('%x'%x for x in v))
for x in v:
    if 0xe1000000<=x<0xf8000000 or 0xe0000000<=x: 
        b=K.rd(x,64)
        if len(b)==64: print('%08x:'%x,' '.join('%08x'%y for y in struct.unpack('<16I',b)))
