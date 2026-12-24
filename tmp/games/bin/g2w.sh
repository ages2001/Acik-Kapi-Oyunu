#!/bin/bash
# g2w.sh rex|wine SECS [KEYS]: the GTA 2 demo under Wine with either DirectX
cd "/tmp/games/wpfx/drive_c/Program Files/GTA2 DEMO"; /tmp/games/bin/sys32.sh $1
if [ $1 = rex ]; then export WOVR="ddraw,dsound,dinput,dinput8,d3d8,d3d9=n;winedbg.exe=d" WENV="REX_TRACE=Z:\\tmp\\games\\w\\g2tr.txt REX_DXCALLS=${CALLS:-0} REX_DXAPI=${API:-0}"; rm -f /tmp/games/w/g2tr.txt; else export WOVR="winedbg.exe=d"; fi
(timeout ${T:-60} /tmp/games/bin/wine.sh $VD gta2.exe >/tmp/games/w/g2.log 2>&1 &)
python3 -c "import time; time.sleep($2)"; /tmp/games/bin/wshot.sh
