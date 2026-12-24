#!/bin/bash
# blk.sh N : cover Excel by a console program up to N times with the drawing trace on, stop when a black piece is left in its bars
source /home/claude/out/office/env.sh
for i in $(seq 1 $1); do n=$($V get D:/T1/GDI.TXT 2>/dev/null| wc -l); $V q key scroll_lock >/dev/null
HOW=task timeout 90 /tmp/apps/bin/pr.sh /tmp/apps/o/MEMST.EXE 60 "" >/dev/null 2>&1; sleep 5; $V q key scroll_lock >/dev/null; sleep 1; $V shot /tmp/apps/blk.png >/dev/null
r=$(python3 -I - <<'P'
from PIL import Image
im=Image.open('/tmp/apps/blk.png').convert('L'); o=[]
for y in range(0,474,6):
    x=0
    while x<632:
        if all(p==0 for p in im.crop((x,y,x+16,y+6)).tobytes()): o.append((x,y)); break
        x+=8
print(o[:6])
P
); echo "$i $r $n"; [ "$r" != "[]" ] && break; done
$V get D:/T1/GDI.TXT > /tmp/apps/gblk.txt; sed -i "1,${n}d" /tmp/apps/gblk.txt; wc -l /tmp/apps/gblk.txt
