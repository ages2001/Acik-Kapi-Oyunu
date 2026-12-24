#!/bin/bash
# wk.sh STEP... : play in Wine's display :81 - KEY[+KEY]:SECONDS holds keys, -:SECONDS waits, shot:FILE a picture (small)
export DISPLAY=:81
for s in "$@"; do k=${s%%:*}; v=${s#*:}
  case $k in
    -) python3 -c "import time; time.sleep($v)";;
    shot) import -window root $v;;
    *) ks=$(echo $k | tr + ' '); for q in $ks; do xdotool keydown $q; done; python3 -c "import time; time.sleep($v)"; for q in $ks; do xdotool keyup $q; done;;
  esac
done
