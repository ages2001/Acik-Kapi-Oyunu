#!/bin/bash
# mk.sh NAME [lib...] : src/test/NAME.c of the tree -> /tmp/apps/o/NAME.EXE (console, NT 3.1)
source /home/claude/out/apps/env.sh; cd $REPO; n=$1; shift; cl=""; for l in ${*:-$(sed -n "s/^$n  *//p" src/test/probes.lst)}; do cl="$cl library $l"; done
N=$(echo $n | tr a-z A-Z); wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -I"$WATCOM/h" -I"$WATCOM/h/nt" src/test/$n.c -fo=/tmp/apps/o/$n.obj && wlink SYS nt op quiet op osversion=3.10 runtime console=3.10 name /tmp/apps/o/$N.EXE file {/tmp/apps/o/$n.obj} $cl && echo /tmp/apps/o/$N.EXE
