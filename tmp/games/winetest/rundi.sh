#!/bin/bash
# rundi.sh native|rex MODULE : Wine's DirectInput tests against Wine's own or REXDX
mkdir -p /tmp/games/winetest/di_$1; cd /tmp/games/winetest/di_$1; cp ../DIT.EXE .; O="winedbg.exe=d"; [ $1 = rex ] && { O="dinput,dinput8=n;winedbg.exe=d"; cp /home/claude/wt/games/bin/x86/REXDX.dll dinput.dll; cp dinput.dll dinput8.dll; }
WOVR="$O" timeout ${T:-300} /tmp/games/bin/wine.sh DIT.EXE $2 > ../di_$1-$2.log 2>&1; tail -n 1 ../di_$1-$2.log | cut -c1-200
