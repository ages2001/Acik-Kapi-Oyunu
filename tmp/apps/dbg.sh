#!/bin/bash
# dbg.sh MODE PN SECONDS CMDLINE...   (VM booted with gdb) : ntg in the background, run CMDLINE, wait, screenshot, print
source /tmp/apps/env.sh
MODE=$1; PN=$2; S=$3; shift 3
rm -f $VM/ntg.out
(MODE=$MODE PN=$PN timeout $S gdb -q -batch -x /tmp/apps/ntg.py >/tmp/apps/gdb.log 2>&1 &)
python3 -c "import time; time.sleep(4)"
$V run "$*"
$V change 100; $V settle 8 $S
$V shot /tmp/apps/dbg.png
cut -c1-${W:-900} $VM/ntg.out | tail -${T:-60}
