#!/bin/bash
# flc.sh FILE... DEST : fl.sh, and again until the files on the guest's disk are these (3 tries)
source /tmp/apps/env.sh; D="${@: -1}"; G=$(echo "$D" | tr '\\' '/')
for t in 1 2 3; do
  /tmp/apps/fl.sh "$@"; ok=1
  for a in "${@:1:$(($#-1))}"; do s="${a%%=*}"; n=$(basename "$s" | tr a-z A-Z); [[ "$a" == *=* ]] && n="${a#*=}"; $V get "$G/$n" /tmp/apps/x/fl.chk >/dev/null 2>&1; cmp -s "$s" /tmp/apps/x/fl.chk || ok=0; done
  [ $ok = 1 ] && { echo "arrived"; exit 0; }; python3 -c "import time; time.sleep(3)"
done; echo "NOT arrived"; exit 1
