#!/bin/bash
# go.sh NAME MAXSECONDS [boot options] : run D:\MED\NAME.BAT in the (booted here) VM, pictures every IV s, until DONE.TXT is there
# the guest's clock goes with its instructions (ICOUNT; empty: real time)
source /home/claude/out/media/env.sh; cd $VM; N=$1; T=$2; shift 2; V="python3 /tmp/media/bin/vm.py"
export REFDIR=/tmp/media/ref ICOUNT=${ICOUNT-shift=2,sleep=on} EXTRA="${EXTRA--audiodev wav,id=a,path=/tmp/media/snd.wav,out.frequency=44100 -device AC97,audiodev=a}"
[ -n "$NOBOOT" ] || { $V rm D:/MED/DONE.TXT > /dev/null 2>&1; $V boot "$@" | tail -1; $V run "D:\\MED\\$N.BAT"; }
t0=$(date +%s); i=0
while [ $(($(date +%s)-t0)) -lt $T ]; do i=$((i+1)); python3 -c "import time; time.sleep(${IV:-10})"; $V shot /tmp/media/w/${N}_$i.png > /dev/null; $V ls D:/MED | grep -q "^DONE  *TXT" && break; done
echo "$i pictures, $(($(date +%s)-t0)) s, $($V ls D:/MED | grep -q "^DONE  *TXT" && echo done || echo NOT DONE)"; uptime
