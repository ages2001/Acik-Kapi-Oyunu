#!/bin/bash
# rufw.sh NAME IMAGE : Rufus is up in the middle of the screen: choose IMAGE, START, confirm; pictures /tmp/os/NAME-*.png
source /home/claude/out/os/env.sh; n=$1; cd /tmp/os
$V q rclick 530 126 wait 8 type "$2" key ret wait 10 shot /tmp/os/$n-a.png key spc wait 12 shot /tmp/os/$n-b.png key shift-tab wait 1 key spc wait 3 shot /tmp/os/$n-c.png >/dev/null
p=; same=0
for i in $(seq 1 60); do sleep 8; $V shot /tmp/os/$n-d.png >/dev/null; h=$(md5sum < /tmp/os/$n-d.png); [ "$h" = "$p" ] && same=$((same+1)) || same=0; p=$h; [ $same -ge 5 ] && break; done
echo "$((i*8)) s"
