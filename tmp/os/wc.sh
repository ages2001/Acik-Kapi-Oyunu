#!/bin/bash
# wc.sh SOURCE.c OUT.EXE [libs] - a small Open Watcom program that needs no REX (runs on Windows 95 as it is)
cd /home/claude/wt/os; . build/rexenv.sh > /dev/null 2>&1
S=$1; O=$2; shift 2
wcc386 -bt=nt -q -s -w2 -oaxt -bm -I"$WATCOM/h" -I"$WATCOM/h/nt" "$S" -fo="$O.obj" || exit 1
L=""; for l in "$@"; do L="$L library $l"; done
wlink SYS nt_win op quiet name "$O" file {"$O.obj"} $L || exit 1
rm -f "$O.obj"; ls -l "$O"
