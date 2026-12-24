#!/bin/bash
# pccw.sh NAME [wlink directives] : NAME.C -> NAME.EXE for NT 3.1 (window program)
source /home/claude/out/java/env.sh; cd /tmp/java/probe; n=$1; shift; rm -f $n.EXE
wcc386 -bt=nt -q -s -w2 -ox -I$WATCOM/h -I$WATCOM/h/nt $n.C -fo=$n.o && wlink SYS nt_win op quiet op osversion=3.10 file $n.o runtime windows=3.10 name $n.EXE "$@"
