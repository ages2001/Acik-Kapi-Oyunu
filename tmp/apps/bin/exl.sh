#!/bin/bash
# exl.sh BAT PN TRACEFILE(D:/T1/..) 'BP list' SECS [NARG] : reboot, start an Office program, attach ntg.py (api) when its process has started
source /home/claude/out/office/env.sh; /tmp/apps/bin/mygdb.sh stop; $V state | grep -q running && $V off | tail -1
MEM=384 $V boot deploy gdb | tail -1; n0=$($V get $3 2>/dev/null | head -c 60)
$V fl /tmp/office/bat/$1.BAT; $V run "A:\\$1.BAT"
for t in $(seq 1 60); do python3 -c "import time; time.sleep(2)"; $V get $3 2>/dev/null > /tmp/apps/exl.tr; [ "$(head -c 60 /tmp/apps/exl.tr)" != "$n0" ] && grep -q "process start.*$2" /tmp/apps/exl.tr && break; done; echo "process seen after $((t*2)) s"
(MODE=api PN=$2 MAXN=${MAXN:-4000} NARG=${6:-6} CHAIN=${CHAIN:-0} BP="$4" OUT=/tmp/apps/exl.txt exec timeout $5 gdb -q -batch -x /home/claude/sr/ntg.py >/tmp/apps/gdb.log 2>&1) & echo $! > /tmp/apps/mygdb.pid; disown
