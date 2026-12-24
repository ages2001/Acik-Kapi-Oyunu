#!/bin/bash
# o12.sh : Office 2007's setup from a fresh boot to the page after the licence (key typed from the user's file, never shown)
source /home/claude/out/office/env.sh; V2="python3 /tmp/office/bin/vm.py"
[ -n "$NOBOOT" ] || { $V2 boot deploy; $V2 run 'D:\APPS\O12.BAT'; }
# the key page: its title.  The key is typed nowhere else
AT="python3 -I /tmp/office/bin/atkey.py"
$AT 900 || { echo "NO KEY PAGE - nothing typed"; exit 1; }
python3 -c "import time; time.sleep(3)"
$V2 q rclick 200 232 wait 1 >/dev/null
$AT && python3 -I /tmp/office/bin/typekey.py $VM/q.sock
ok() { python3 - <<'P'
import subprocess, os, sys
from PIL import Image
subprocess.run(['python3', '/home/claude/sr/qmp.py', '/home/claude/vm/office/q.sock', 'shot', '/dev/shm/o.png'], capture_output=True)
im = Image.open('/dev/shm/o.png').convert('RGB'); im.load(); os.unlink('/dev/shm/o.png')
n = sum(1 for x in range(384, 410) for y in range(220, 244) if im.getpixel((x, y))[1] > 180 and im.getpixel((x, y))[0] < 100)
sys.exit(0 if n > 10 else 1)
P
}
acc=0
# one check of the key takes up to a minute on a busy host, and every new entry starts another: wait for the mark, type again only when the field is not full
python3 -I /tmp/office/bin/tick.py 420 && acc=1
for g in 0.8 1.5; do [ $acc = 1 ] && break; { $AT || { echo "key page gone"; exit 1; }; python3 -I /tmp/office/bin/typekey.py $VM/q.sock again $g > /dev/null; }; python3 -I /tmp/office/bin/tick.py 180 && acc=1; done
[ $acc = 1 ] && echo "key accepted" || { echo "KEY NOT ACCEPTED"; exit 1; }
PG="python3 -I /tmp/office/bin/page.py"
$V2 q rclick 564 447 wait 3 >/dev/null
# the licence page, or (Setup remembers that it was accepted) the choice at once
W=""; for k in $(seq 1 40); do $PG licence 3 >/dev/null && { W=l; break; }; $PG choose 3 >/dev/null && { W=c; break; }; done
echo "after the key: page '$W'"
if [ "$W" = l ]; then
$V2 settle 4 60 >/dev/null; $V2 shot /tmp/office/licence.png >/dev/null
$V2 q rclick 91 439 wait 5 rclick 564 447 wait 3 >/dev/null
$PG choose 240 || { $V2 q rclick 564 447 wait 3 >/dev/null; $PG choose 120 || { echo "NO CHOICE PAGE"; exit 1; }; }
elif [ "$W" != c ]; then $V2 shot /tmp/office/licence.png >/dev/null; echo "NEITHER PAGE"; exit 1; fi
$V2 settle 4 60 >/dev/null
