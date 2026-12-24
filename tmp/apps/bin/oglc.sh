#!/bin/bash
# oglc.sh PN OGLBASE OUT SECS X Y [regex] : OGL.DLL functions with their status while the mouse clicks at X,Y
source /home/claude/out/office/env.sh; export OGB=$2; R=${7:-'^Gdip(Create|Clone|Bitmap|Get(Image|HBit|DC)|Draw|Image|ReleaseDC|Measure|Fill|LoadImage)'}
BP=$(python3 - "$R" <<'P'
import re,sys,os
B=int(os.environ['OGB'],16); print(','.join('0x%x'%(B+int(l.split()[1],16)) for l in open('/tmp/apps/ogl.exp') if re.search(sys.argv[1],l.split()[0])))
P
)$EXTRA
(MODE=api PN=$1 MAXN=${MAXN:-6000} NARG=${NARG:-6} BP="$BP" OUT=/tmp/apps/ogl.raw exec timeout $4 gdb -q -batch -x /home/claude/sr/ntg.py >/tmp/apps/gdb.log 2>&1) & echo $! > /tmp/apps/mygdb.pid
sleep 16; $V q rclick $5 $6 >/dev/null; wait; rm -f /tmp/apps/mygdb.pid; python3 /tmp/apps/bin/ogn.py /tmp/apps/ogl.raw $3 $2; wc -l $3
