#!/bin/bash
# wt.sh NAME : build /tmp/apps/w/NAME.c as NAME.EXE (4.0: goes through REX) and NAME3.EXE (3.10)
source /tmp/apps/env.sh; cd /tmp/apps/w; . $REPO/build/rexenv.sh; wcl386 -q -bt=nt -l=nt -fe=$1.exe -fo=$1.obj $1.c $LIBS > /tmp/apps/x.log 2>&1 || { head /tmp/apps/x.log; exit 1; }
python3 -I - $1 <<'P'
import struct,sys
p='/tmp/apps/w/%s'%sys.argv[1]; d=bytearray(open(p+'.exe','rb').read()); o=struct.unpack_from('<I',d,0x3c)[0]
for s,v in ((p+'3.exe',(3,10)),(p+'.exe',(4,0))): struct.pack_into('<HH',d,o+24+48,*v); open(s,'wb').write(d)
P
