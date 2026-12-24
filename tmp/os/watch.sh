#!/bin/bash
# watch.sh SECONDS NAME - pictures every 12 s; stops and keeps the evidence when Windows is in text mode or the VM is paused
source /home/claude/out/os/env.sh; T0=$(date +%s); n=0
while [ $(( $(date +%s) - T0 )) -lt $1 ]; do
  n=$((n+1)); R=$($V shot /tmp/os/$2$n.png 2>&1 | tail -1); echo -n "$(stat -c %s /tmp/os/$2$n.png 2>/dev/null) "
  case "$R" in *720*|*"(640, 400)"*|"") echo; echo "TEXT MODE OR NO ANSWER: $R"; python3 /tmp/os/hmp.py "info status" "info registers" > /tmp/os/crash-regs.txt 2>&1; python3 /tmp/os/hmp.py 'pmemsave 0 0x10000000 "/tmp/os/crash.bin"' >/dev/null 2>&1; ls -la /tmp/os/crash.bin; break;; esac
  sleep 12
done; echo; date
