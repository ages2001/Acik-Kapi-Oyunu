#!/bin/bash
# apitr.sh PN SECONDS BP CMDLINE : API trace of one program (NARG, CHAIN from the environment)
source /tmp/apps/env.sh
PN=$1; S=$2; export BP=$3; shift 3
rm -f $VM/ntg.out
(MODE=api PN=$PN MAXN=${MAXN:-3000} NARG=${NARG:-7} CHAIN=${CHAIN:-0} timeout $S gdb -q -batch -x /tmp/apps/ntg.py >/tmp/apps/gdb.log 2>&1 &)
python3 -c "import time; time.sleep(4)"
$V run "$*"
