#!/bin/bash
# run D9TEST under Wine with Wine's d3d9 (once) and with REXDX, compare
cd /tmp/games/t; R=/home/claude/wt/games
[ -s /tmp/games/d9/wine/D9TEST.TXT ] && [ "$1" != wine ] || timeout 200 /tmp/games/bin/wine.sh D9TEST.EXE 'Z:\tmp\games\d9\wine'
cp $R/bin/x86/REXDX.dll /tmp/games/t/REXDX.DLL
WENV="REX_TRACE=Z:\\tmp\\games\\d9\\tr.txt" timeout 200 /tmp/games/bin/wine.sh D9TEST.EXE 'Z:\tmp\games\d9\rex' REXDX.DLL $S; echo "exit $?"
