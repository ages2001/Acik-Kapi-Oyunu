#!/bin/bash
# probe.sh NAME [lib...] : build one console probe of src/test for NT 3.1 and up -> build/obj/test/NAME.EXE
source /home/claude/out/nt/env.sh; cd $REPO; . build/rexenv.sh 2>/dev/null; t=$1; shift; OBJ=build/obj; cl=""; for l in "$@"; do cl="$cl library $l"; done
wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -I"$WATCOM/h" -I"$WATCOM/h/nt" "src/test/$t.c" -fo="$OBJ/nt31-$t.obj" || exit 1
wlink SYS nt op quiet op osversion=3.10 file $OBJ/nt31-rexgro.obj runtime console=3.10 name "$OBJ/test/$(echo $t | tr a-z A-Z).exe" file {"$OBJ/nt31-$t.obj"} $cl && ls -la "$OBJ/test/$(echo $t | tr a-z A-Z).exe"
