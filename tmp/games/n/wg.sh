#!/bin/bash
# wg.sh DIR SECONDS CMD... : a game under Wine with REXDX, trace /tmp/games/n/wg.txt, picture n/wg.png
cd "$1"; s=$2; shift 2; rm -f /tmp/games/n/wg.txt
export WOVR="ddraw,dsound,dinput,dinput8,d3d8,d3d9=n;winedbg.exe=d" WENV="REX_TRACE=Z:\\tmp\\games\\n\\wg.txt $XENV"
(setsid timeout ${T:-60} nice -n 5 /tmp/games/bin/wine.sh "$@" > /tmp/games/n/wg.log 2>&1 &)
python3 -c "import time; time.sleep($s)"; DISPLAY=:81 import -window root /tmp/games/n/wg.png; grep -v "frames in" /tmp/games/n/wg.txt | tail -12; grep "frames in" /tmp/games/n/wg.txt | tail -1
