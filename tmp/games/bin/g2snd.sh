#!/bin/bash
# g2snd.sh rex|wine OUT.wav : the GTA 2 demo under Wine, its sound recorded in real time: menu, then the level; dsound = REXDX or Wine's own
W=$2; rm -f $W.k; cd "/tmp/games/wpfx/drive_c/Program Files/GTA2 DEMO"; /tmp/games/bin/sys32.sh rex
S=/tmp/games/wpfx/drive_c/windows/system32; [ $1 = wine ] && cp /tmp/games/w/sys/dsound.dll $S/dsound.dll
if [ $1 = rex ]; then DS=n; else DS=b; fi
export WOVR="ddraw,dinput,dinput8,d3d8,d3d9=n;dsound=$DS;winedbg.exe=d" WENV="REX_TRACE=Z:\\tmp\\games\\w\\g2tr.txt REX_DXCALLS=0 REX_DXAPI=${API:-0}"; rm -f /tmp/games/w/g2tr.txt
export PULSE_SERVER=unix:/tmp/games/pulse/native
timeout ${T:-75} parec -d n.monitor --file-format=wav $2 & P=$!
date +%s.%N > $2.t
(timeout ${T:-75} /tmp/games/bin/wine.sh gta2.exe >/tmp/games/w/g2.log 2>&1 &)
shift 2; for k in "$@"; do echo "$(date +%s.%N) $k" >> $W.k; /tmp/games/bin/wk.sh "$k"; done
wait $P
