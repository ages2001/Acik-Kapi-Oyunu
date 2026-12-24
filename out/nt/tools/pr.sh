#!/bin/bash
# pr.sh FILE.c [lib...] : build one throw-away console probe (any folder) -> beside it, FILE.EXE ; runs native on NT 3.1 and later
source /home/claude/out/nt/env.sh; f=$(readlink -f "$1"); shift; n=$(basename "$f" .c); D=$(dirname "$f"); cd $REPO; . build/rexenv.sh 2>/dev/null; OBJ=build/obj; cl=""; for l in "$@"; do cl="$cl library $l"; done
wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -I"$WATCOM/h" -I"$WATCOM/h/nt" "$f" -fo="$D/$n.obj" || exit 1
X="$D/$(echo $n | tr a-z A-Z).EXE"
wlink SYS nt op quiet op osversion=3.10 file $OBJ/nt31-rexgro.obj runtime console=3.10 name "$X" file {"$D/$n.obj"} $cl && ls -la "$X"
