#!/bin/bash
# mkt.sh NAME : one of the DirectX probes alone
cd /home/claude/wt/games; export WATCOM=/opt/watcom PATH=/opt/watcom/binl64:$PATH; O=build/obj; t=$1; T=$(echo $t | tr a-z A-Z)
wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -I$WATCOM/h -I$WATCOM/h/nt -I$WATCOM/h/nt/directx src/test/$t.c -fo=$O/nt31-$t.obj || exit 1
wlink SYS nt op quiet op osversion=3.10 file $O/nt31-rexgro.obj runtime console=3.10 name $O/test/$T.exe file {$O/nt31-$t.obj} library $WATCOM/lib386/nt/directx/dxguid.lib
