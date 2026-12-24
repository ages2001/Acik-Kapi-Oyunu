#!/bin/bash
# w31.sh OUT.EXE SRC.c [gui] [LIBS...] : a small test program for NT 3.1 (Watcom), subsystem 3.10
export WATCOM=/opt/watcom PATH=/opt/watcom/binl64:$PATH INCLUDE=/opt/watcom/h/nt:/opt/watcom/h
O=$1; S=$2; shift 2; K=console; L=""; for a in "$@"; do if [ "$a" = gui ]; then K=windows; else L="$L library $a"; fi; done
T=$(mktemp -d); wcc386 -zq -bt=nt -mf -5s -ox "$S" -fo=$T/a.obj | grep -v "W202\|W1[0-9][0-9]" ; wlink SYS nt op quiet op stack=262144 op osversion=3.10 runtime $K=3.10 name "$O" file $T/a.obj $L; ls -la "$O"; rm -r "$T"
