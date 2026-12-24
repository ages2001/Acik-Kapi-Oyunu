#!/bin/bash
# g31.sh menu : start the GTA 2 demo from its own folder on NT 3.1 and wait for its menu; g31.sh wait REF.png X0 Y0 X1 Y1 SECS : until that part of the screen is like the picture
source /tmp/games/bin/v.sh
like() { $V shot /tmp/games/t/like.png >/dev/null; python3 -I - "$@" <<'P'
import sys
from PIL import Image, ImageChops, ImageStat
b=tuple(int(x) for x in sys.argv[2:6]); a=Image.open('/tmp/games/t/like.png').convert('RGB').crop(b); r=Image.open(sys.argv[1]).convert('RGB').crop(b)
m=sum(ImageStat.Stat(ImageChops.difference(a,r)).mean)/3; sys.exit(0 if m<float(sys.argv[6] if len(sys.argv)>6 else 25) else 1)
P
}
waitlike() { local n=${6:-60}; for ((i=0;i<n;i+=2)); do like $1 $2 $3 $4 $5 && { echo "seen after $i s"; return 0; }; python3 -c "import time; time.sleep(1.4)"; done; echo "NOT seen in $n s"; return 1; }
case $1 in
menu) $V run 'D:\DEMO\G2.BAT'; waitlike /tmp/games/t/k_menu.png 280 50 500 140 ${2:-120};;
wait) shift; waitlike "$@";;
esac
