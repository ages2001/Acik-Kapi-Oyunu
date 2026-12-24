#!/bin/bash
# runds.sh native|rex MODULE : Wine's DirectSound tests against Wine's own or REXDX (Wine without a sound card: the null driver)
mkdir -p /tmp/games/winetest/ds_$1; cd /tmp/games/winetest/ds_$1; cp ../DST.EXE .; O="winedbg.exe=d"; [ $1 = rex ] && { O="dsound=n;winedbg.exe=d"; cp /home/claude/wt/games/bin/x86/REXDX.dll dsound.dll; }
WOVR="$O" timeout ${T:-300} nice -n 10 /tmp/games/bin/wine.sh DST.EXE $2 > ../ds_$1-$2.log 2>&1; tail -n 1 ../ds_$1-$2.log | cut -c1-200
