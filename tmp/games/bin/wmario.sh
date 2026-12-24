#!/bin/bash
# Mario under Wine: wmario.sh rex|wine  (REXDX as system32\d3d9.dll, or Wine's own put back); CALLS=n
cd /home/claude/gamesrc/MARIO; S=/tmp/games/wpfx/drive_c/windows/system32
if [ "$1" = rex ]; then cp /home/claude/wt/games/bin/x86/REXDX.dll $S/d3d9.dll; export WOVR="d3d9=n" WENV="REX_TRACE=Z:\\tmp\\games\\m\\trw.txt REX_DXCALLS=${CALLS:-0}"
else cp /tmp/games/w/d3d9_wine.dll $S/d3d9.dll; export WOVR="d3d9=b"; fi
exec /tmp/games/bin/wine.sh "world CH.exe"
