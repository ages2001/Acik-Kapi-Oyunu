#!/bin/bash
# exb.sh BAT PN TRACEFILE SECS : reboot, start, attach bpt.py (BPS from the environment) when the process has started; waits for its end
source /home/claude/out/office/env.sh; /tmp/apps/bin/mygdb.sh stop; $V state | grep -q running && $V off | tail -1
MEM=384 $V boot deploy gdb | tail -1; n0=$($V get $3 2>/dev/null | head -c 60)
$V fl /tmp/office/bat/$1.BAT; $V run "A:\\$1.BAT"
for t in $(seq 1 60); do sleep 2; $V get $3 2>/dev/null > /tmp/apps/exl.tr; [ "$(head -c 60 /tmp/apps/exl.tr)" != "$n0" ] && grep -q "process start.*$2" /tmp/apps/exl.tr && break; done; echo "process seen after $((t*2)) s"
OUT=/tmp/apps/bpt.out SECS=$4 timeout $(( $4 + 40 )) gdb -q -batch -x /tmp/apps/bin/bpt.py > /tmp/apps/gdb.log 2>&1 & echo $! > /tmp/apps/mygdb.pid
wait; rm -f /tmp/apps/mygdb.pid; cut -c1-160 /tmp/apps/bpt.out | head -${LINES1:-80}
