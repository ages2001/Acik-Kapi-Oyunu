#!/bin/bash
# wcx.sh SRC.c OUT.EXE [console|windows] [libs...] : a guest probe with Open Watcom, loads on NT 3.1
source /home/claude/out/office/env.sh; cd $REPO; OBJ=$REPO/build/obj; s=$1; o=$2; k=${3:-console}; shift 3; cl=""; for l in "$@"; do cl="$cl library $l.lib"; done
wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -I"$WATCOM/h" -I"$WATCOM/h/nt" "$s" -fo=/tmp/office/wcx.obj || exit 1
[ $k = console ] && y=nt || y=nt_win
wlink SYS $y op quiet op osversion=3.10 file "$OBJ/nt31-rexgro.obj" runtime $k=3.10 name "$o" file /tmp/office/wcx.obj $cl
