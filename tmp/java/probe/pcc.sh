#!/bin/bash
# pcc.sh NAME [libs] : NAME.C -> NAME.EXE for NT 3.1 (console)
source /home/claude/out/java/env.sh; cd /tmp/java/probe; export INCLUDE=/opt/watcom/h:/opt/watcom/h/nt
n=$1; shift; rm -f $n.EXE; wcc386 -zq -bt=nt -ox -fo=$n.o $n.C && wlink op q system nt op version=3.10 runtime console=3.10 name $n.EXE file $n.o "$@"
