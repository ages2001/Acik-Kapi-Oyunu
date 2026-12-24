#!/bin/bash
# pk.sh LIMIT_KB cmd... : runs with a limit of memory, says the peak
L=$1; shift; ulimit -v $L; "$@" & P=$!; m=0; while kill -0 $P 2>/dev/null; do for q in $P $(pgrep -P $P); do r=$(awk '/VmRSS/{print $2}' /proc/$q/status 2>/dev/null); [ "${r:-0}" -gt $m ] && m=$r; done; python3 -c "import time; time.sleep(0.3)"; done; wait $P; echo "rc $? peak $m kB"
