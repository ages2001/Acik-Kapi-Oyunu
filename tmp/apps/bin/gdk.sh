#!/bin/bash
# gdk.sh OUT SECS 'names' KEYS... : like gdx.sh, but these keys are pressed
source /home/claude/out/office/env.sh; o=$1; s=$2; n=$3; shift 3
BP=$(python3 - "$n" <<'P'
import sys
m={}
for l in open('/home/claude/wt/apps/build/obj/REXSHIM.map',encoding='latin1'):
    w=l.split()
    if len(w)==2 and w[1].startswith('_rex_'): m[w[1][5:].split('@')[0]]=w[0].rstrip('*+')
g={}
for l in open('/tmp/apps/ogl.exp'): a,b=l.split(); g[a]=int(b,16)+int(__import__('os').environ.get('OGB','2700000'),16)
o=[]
for n in sys.argv[1].split(','):
    o.append(n.replace('USER32:','USER32!') if n.startswith('USER32:') else '0x%x'%g[n] if n in g else '0x'+m[n[1:]] if n[0]=='+' and n[1:] in m else 'GDI32!'+n.lstrip('+'))
print(','.join(o))
P
)
(MODE=api PN=EXCEL MAXN=${MAXN:-6000} NARG=${NARG:-7} CHAIN=${CHAIN:-0} BP="$BP" OUT=/tmp/apps/gdx.raw exec timeout $s gdb -q -batch -x /home/claude/sr/ntg.py >/tmp/apps/gdb.log 2>&1) & echo $! > /tmp/apps/mygdb.pid
sleep 16; for k in "$@"; do if [ "$k" = - ]; then sleep 12; else $V q key $k >/dev/null; sleep 1; fi; done; wait; rm -f /tmp/apps/mygdb.pid
python3 /tmp/apps/bin/ogn.py /tmp/apps/gdx.raw $o ${OGB:-2700000}; python3 - $o <<'P'
import sys,re
m={}
for l in open('/home/claude/wt/apps/build/obj/REXSHIM.map',encoding='latin1'):
    w=l.split()
    if len(w)==2 and w[1].startswith('_rex_'): m[int(w[0].rstrip('*+'),16)]='rex:'+w[1][5:].split('@')[0]
t=open(sys.argv[1]).read(); t=re.sub(r'0x(3c[0-9a-f]{6})',lambda x:m.get(int(x.group(1),16),x.group(0)),t); open(sys.argv[1],'w').write(t)
P
wc -l $o
