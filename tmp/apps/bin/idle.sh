#!/bin/bash
# idle.sh [MAX] : wait until the guest's processor is idle in at least half of the looks of 4 seconds
source /home/claude/out/office/env.sh; t0=$(date +%s); while :; do i=$(OUT=/tmp/apps/prof2.json python3 /tmp/apps/bin/prof.py 4 12 | sed -n 's/.*(HLT) \([0-9]*\) %.*/\1/p'); [ "${i:-0}" -ge 50 ] && { echo "idle after $(( $(date +%s)-t0 )) s"; exit 0; }; [ $(( $(date +%s)-t0 )) -gt ${1:-240} ] && { echo "still busy ($i % idle)"; exit 1; }; sleep 3; done
