#!/bin/bash
# opic.sh BATCH SECS [GAP] : starts a program by its batch file from the floppy, a picture whenever the screen has changed and stands still (at most SECS) -> /tmp/office/pic/BATCH-n.png
source /home/claude/out/office/env.sh; V2="python3 /tmp/office/bin/vm.py"; mkdir -p /tmp/office/pic; rm -f /tmp/office/pic/$1-*.png; t0=$(date +%s); n=0
[ -n "$NORUN" ] || { $V2 fl /tmp/office/bat/$1.BAT; $V2 run "A:\\$1.BAT"; }
while [ $(( $(date +%s) - t0 )) -lt $2 ]; do
  python3 -c "import time; time.sleep(${3:-4})"; $V2 shot /tmp/office/pic/$1-t.png >/dev/null
  if ! cmp -s /tmp/office/pic/$1-t.png /tmp/office/pic/$1-l.png; then n=$((n+1)); cp /tmp/office/pic/$1-t.png /tmp/office/pic/$1-l.png; cp /tmp/office/pic/$1-t.png /tmp/office/pic/$1-$(printf %02d $n).png; echo "$n at $(( $(date +%s) - t0 )) s"; fi
done
rm -f /tmp/office/pic/$1-t.png /tmp/office/pic/$1-l.png
