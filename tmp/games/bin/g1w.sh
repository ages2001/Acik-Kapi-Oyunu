#!/bin/bash
# g1w.sh rex|wine SECS : GTA 1 (freeware release) under Wine with either DirectX; T = how long it may run
cd "/tmp/games/wpfx/drive_c/Program Files/Rockstar Games/Grand Theft Auto/WINO"; /tmp/games/bin/sys32.sh $1
if [ $1 = rex ]; then export WOVR="ddraw,dsound,dinput,dinput8,dplayx=n;winedbg.exe=d" WENV="REX_TRACE=Z:\\tmp\\games\\w\\g1tr.txt REX_DXAPI=${API:-0}"; rm -f /tmp/games/w/g1tr.txt; else export WOVR="winedbg.exe=d"; fi
(timeout ${T:-60} /tmp/games/bin/wine.sh explorer /desktop=g1,${DT:-800x600} "Grand Theft Auto.exe" >/tmp/games/w/g1.log 2>&1 &)
python3 -c "import time; time.sleep($2)"; /tmp/games/bin/wshot.sh
