#!/bin/bash
# wseq.sh OUT.png STEP... : steps as wk.sh, and a sheet of all pictures; STEP KEY:HOLD:WAIT - press KEY for HOLD s, wait WAIT s, take a picture
o=$1; shift; export DISPLAY=:81; n=0; L=""
for s in "$@"; do IFS=: read k h w <<<"$s"; if [ "$k" != - ]; then xdotool keydown $k; python3 -c "import time; time.sleep($h)"; xdotool keyup $k; fi; python3 -c "import time; time.sleep($w)"; n=$((n+1)); import -window root /tmp/games/w/sq$n.png; L="$L /tmp/games/w/sq$n.png"; done
python3 -I /tmp/games/bin/wsheet.py $o $L
