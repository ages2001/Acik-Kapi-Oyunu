#!/bin/bash
# re95.sh [FILE...] : 95 restarted with the whole new build, old copies beside the programs removed while it is off
source /home/claude/out/os/env.sh; cd /tmp/os
($V off | tail -1; [ "$($V state)" = off ] || $V kill | tail -1); [ -n "$1" ] && $V put "$@" C:/ | tail -1
for d in 'C:\' 'C:\WXP\' 'C:\W2K\' 'C:\PROGRA~1\7-ZIP\' 'C:\PROGRA~1\NOTEPA~1\' 'C:\WXP\PINBALL\'; do for f in REXSHIM REXUNI REXCORE; do $V rm "$d$f.DLL" >/dev/null 2>&1; done; done
$V boot deploy | tail -1
