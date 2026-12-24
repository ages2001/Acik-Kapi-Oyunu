#!/bin/bash
# cw2k.sh SYS CMD... : programs natively on 2000 / XP, a picture each, then Alt+F4
source /home/claude/out/nt/env.sh; export SYS=$1; shift
for p in "$@"; do n=$(basename "$p" .exe | tr a-z A-Z); timeout 40 $V run "$p" >/dev/null; sleep ${W:-7}; $V shot /tmp/os/n-$SYS-$n.png >/dev/null; $V q key alt-f4 wait 2 key n wait 1 >/dev/null; done
