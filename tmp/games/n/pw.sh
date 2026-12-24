#!/bin/bash
# pw.sh DIR SECONDS CMD... : a program under plain Wine (no REX), picture n/wg.png
cd "$1"; s=$2; shift 2; export WOVR="winedbg.exe=d"; (setsid timeout ${T:-60} nice -n 5 /tmp/games/bin/wine.sh "$@" > /tmp/games/n/wg.log 2>&1 &); python3 -c "import time; time.sleep($s)"; DISPLAY=:81 import -window root /tmp/games/n/wg.png; tail -5 /tmp/games/n/wg.log
