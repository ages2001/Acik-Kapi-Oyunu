#!/bin/bash
# build one test program with Open Watcom: cc1.sh SRC.c OUT.EXE [win] [libs...]
source /home/claude/out/games/env.sh; cd $REPO
S=$1; O=$2; shift 2; SYS="SYS nt"; RT="runtime console=3.10"
[ "$1" = win ] && { SYS="SYS nt_win"; RT="runtime windows=3.10"; shift; }
L=""; for l in "$@"; do L="$L library $l"; done
wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -Iinclude -Isrc/shim -Isrc/common -Isrc/dx -I$WATCOM/h -I$WATCOM/h/nt -I$WATCOM/h/nt/directx $S -fo=/tmp/games/t/$(basename $S .c).obj || exit 1
wlink $SYS op quiet op osversion=3.10 file build/obj/nt31-rexgro.obj $RT name $O file {/tmp/games/t/$(basename $S .c).obj} $L 2>&1 | grep -v "^$"
ls -la $O
