#!/bin/bash
# gdx.sh OUT SECS 'names' : GDI32 functions (NT 3.1's own and REXSHIM's) in EXCEL while PgDn / PgUp is pressed
source /home/claude/out/office/env.sh
BP=$(python3 - "$3" <<'P'
import sys
m={}
for l in open('/home/claude/wt/apps/build/obj/REXSHIM.map',encoding='latin1'):
    w=l.split()
    if len(w)==2 and w[1].startswith('_rex_'): m[w[1][5:].split('@')[0]]=w[0].rstrip('*+')
o=[]
for n in sys.argv[1].split(','):
    if n.startswith('+'): o.append('0x'+m[n[1:]] if n[1:] in m else 'GDI32!'+n[1:])
    else: o.append('GDI32!'+n)
print(','.join(o)); print(o,file=sys.stderr)
P
)
(MODE=api PN=EXCEL MAXN=${MAXN:-6000} NARG=${NARG:-7} CHAIN=${CHAIN:-0} BP="$BP" OUT=/tmp/apps/gdx.raw exec timeout $2 gdb -q -batch -x /home/claude/sr/ntg.py >/tmp/apps/gdb.log 2>&1) & echo $! > /tmp/apps/mygdb.pid
sleep 18; $V q key pgdn >/dev/null; sleep 20; $V q key pgup >/dev/null; wait; rm -f /tmp/apps/mygdb.pid
sed -E 's/ [0-9a-f]+ [0-9a-f]+\) ->/) ->/' /tmp/apps/gdx.raw > $1; wc -l $1
