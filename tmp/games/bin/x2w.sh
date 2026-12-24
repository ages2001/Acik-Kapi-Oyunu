#!/bin/bash
# x2w.sh rex|wine SECS : the XXL 2 demo under Wine with either DirectX; T = how long it may run, API = trace calls
cd /tmp/games/x2/g; /tmp/games/bin/sys32.sh $1
if [ $1 = rex ]; then export WOVR="ddraw,dsound,dinput,dinput8,d3d8,d3d9=n;winedbg.exe=d" WENV="REX_TRACE=Z:\\tmp\\games\\w\\x2tr.txt REX_DXCALLS=${CALLS:-0} REX_DXAPI=${API:-0} $XENV"; rm -f /tmp/games/w/x2tr.txt; else export WOVR="winedbg.exe=d"; fi
(timeout ${T:-60} /tmp/games/bin/wine.sh ${EXE:-XXL2DEMO.exe} >/tmp/games/w/x2.log 2>&1 &)
python3 -c "import time; time.sleep($2)"; /tmp/games/bin/wshot.sh
