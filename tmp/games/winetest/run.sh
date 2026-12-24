#!/bin/bash
# run.sh native|rex MODULE : one of Wine's DirectDraw test files against Wine's ddraw or REXDX (as ddraw.dll beside it)
cd /tmp/games/winetest/$1; O="winedbg.exe=d"; [ $1 = rex ] && { O="ddraw=n;winedbg.exe=d"; cp /home/claude/wt/games/bin/x86/REXDX.dll ddraw.dll; }
WOVR="$O" timeout ${T:-300} /tmp/games/bin/wine.sh DDT.EXE $2 > ../$1-$2.log 2>&1; tail -n 1 ../$1-$2.log | cut -c1-200
