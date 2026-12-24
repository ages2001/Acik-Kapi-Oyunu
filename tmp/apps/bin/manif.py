#!/usr/bin/env python3
# manif.py FILE... : subsystem version and supportedOS list of PE files
import sys,re,struct
N={'e2011457':'Vista','35138b9a':'7','4a2f28e3':'8','1f676c76':'8.1','8e0f7a12':'10'}
for f in sys.argv[1:]:
    d=open(f,'rb').read(); pe=struct.unpack_from('<I',d,0x3c)[0]; v=struct.unpack_from('<HH',d,pe+72)
    g=[N.get(x[:8].decode().lower(),x.decode()) for x in re.findall(rb'supportedOS[^>]*?Id\s*=\s*["\']\{([0-9a-fA-F-]{36})\}',d)]
    print(f.split('/')[-1],'subsystem %d.%d'%v,g)
