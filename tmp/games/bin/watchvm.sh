#!/bin/bash
# watchvm.sh MINUTES : pictures of my VM's screen whenever it has changed and come to rest, /tmp/games/wv/NNN.png
source /tmp/games/bin/v.sh; mkdir -p /tmp/games/wv; rm -f /tmp/games/wv/*.png
end=$(( $(date +%s) + $1 * 60 )); n=0
while [ $(date +%s) -lt $end ] && [ ! -f /tmp/games/wv/stop ]; do
  $V change 60 >/dev/null; n=$((n+1)); $V shot /tmp/games/wv/$(printf %03d $n).png >/dev/null
done
rm -f /tmp/games/wv/stop
