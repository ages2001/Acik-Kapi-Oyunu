#!/bin/bash
# b31.sh [deploy] : NT 3.1 up, the message about the failed service answered
source /home/claude/out/os/env31.sh; [ "$($V state)" = running ] && timeout 100 $V off | tail -1
timeout 200 $V boot $1 2>&1 | tail -1
for i in 1 2 3 4 5 6 7 8 9 10 11 12; do $V shot /tmp/os/b31.png >/dev/null; python3 -W ignore -c "
from PIL import Image
im=Image.open('/tmp/os/b31.png').convert('RGB').crop((145,205,182,245)); n=sum(c for c,v in im.getcolors(9999) if v[0]>230 and v[1]>230 and v[2]<60); raise SystemExit(0 if n>200 else 1)" && { sleep 1; $V q rclick 319 296 wait 2 >/dev/null; echo "message answered"; }; sleep 3; done
