#!/bin/bash
# round.sh LIST : programs one after the other through REXLDR, one picture each: $R/NAME.png (R=/tmp/nt/r)
# a line of LIST:  NAME | COMMAND | seconds without a change that count as "ready" [| keys for qmp.py before the picture [| keys to close it (default alt-f4)]]
source /home/claude/out/nt/env.sh; R=${R:-/tmp/nt/r}; mkdir -p $R
while IFS='|' read -r n c s k e; do
  n=$(echo $n); [ -z "$n" ] || [ "${n:0:1}" = "#" ] && continue
  c=$(echo "$c" | sed 's/^ *//;s/ *$//'); s=$(echo $s); t0=$(date +%s)
  echo "== $n: $c  ($(date +%H:%M:%S))"
  $V rex "$c" > /dev/null; $V ready ${s:-8} ${CMAX:-400} | tail -1; $V q shot $R/$n.png > /dev/null
  if [ -n "$(echo $k)" ]; then eval "\$V q $k" > /dev/null; $V settle 4 90 | tail -1; $V q shot $R/$n-2.png > /dev/null; fi
  echo "   ready after $(( $(date +%s) - t0 )) s"
  if [ "$(echo $e)" != "stay" ]; then eval "\$V q ${e:-key alt-f4}" > /dev/null; $V settle 3 60 | tail -1; $V q shot $R/$n-end.png > /dev/null; fi
done < "$1"
echo "== end $(date +%H:%M:%S)"
