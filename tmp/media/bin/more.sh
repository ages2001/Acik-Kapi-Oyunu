#!/bin/bash
# more.sh NAME DONEFILE MAXSECONDS : pictures of the running guest until D:\MED\DONEFILE is there
source /home/claude/out/media/env.sh; cd $VM; V="python3 /tmp/media/bin/vm.py"; t0=$(date +%s); i=0
while [ $(($(date +%s)-t0)) -lt $3 ]; do i=$((i+1)); python3 -c "import time; time.sleep(${IV:-20})"; $V shot /tmp/media/w/${1}_$i.png > /dev/null; $V ls D:/MED | grep -q "^${2%.*} " && break; done
echo "$i pictures, $(($(date +%s)-t0)) s, $($V ls D:/MED | grep -q "^${2%.*} " && echo done || echo NOT DONE)"
