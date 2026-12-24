#!/bin/bash
# bpk.sh SECS KEYS... : bpt.py (BPS from the environment) while these keys are pressed
source /home/claude/out/office/env.sh; s=$1; shift
OUT=/tmp/apps/bpt.out SECS=$s timeout $(( s + 30 )) gdb -q -batch -x /tmp/apps/bin/bpt.py > /tmp/apps/gdb.log 2>&1 & echo $! > /tmp/apps/mygdb.pid
sleep 8; for k in "$@"; do if [ "$k" = - ]; then sleep 8; else $V q key $k >/dev/null; sleep 1; fi; done; wait; rm -f /tmp/apps/mygdb.pid; wc -l /tmp/apps/bpt.out
