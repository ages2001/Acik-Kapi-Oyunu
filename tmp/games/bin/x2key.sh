#!/bin/bash
# x2key.sh KEY:WAIT ... : keys to the guest (KEY - only waits), a picture after each into k1.png..; then all of them in m.png
source /tmp/games/bin/v.sh; n=0
for s in "$@"; do k=${s%%:*}; w=${s#*:}; [ $k = - ] || $V q hmp "sendkey $k ${HOLD:-700}" >/dev/null; python3 -c "import time; time.sleep($w)"; n=$((n+1)); $V shot /tmp/games/t/k$n.png >/dev/null; done
python3 -I - $n <<'P'
from PIL import Image
import sys
n=int(sys.argv[1]); c=min(n,3); w=Image.new('RGB',(480*c,360*((n+c-1)//c)))
for i in range(n): w.paste(Image.open('/tmp/games/t/k%d.png'%(i+1)).convert('RGB').resize((480,360),Image.BOX if 0 else Image.LANCZOS),(480*(i%c),360*(i//c)))
w.save('/tmp/games/t/m.png')
P
