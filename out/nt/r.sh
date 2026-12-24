#!/bin/bash
# r.sh NAME PROGRAM [MAX] [SETTLE] : start PROGRAM through REXLDR, wait for its window and SETTLE seconds without a change, screenshot /tmp/nt/NAME.png
source /home/claude/out/nt/env.sh
t0=$(date +%s); $V rex "$2"; $V ready ${4:-6} ${3:-300}; echo "after $(( $(date +%s) - t0 )) s"; $V shot /tmp/nt/$1.png
