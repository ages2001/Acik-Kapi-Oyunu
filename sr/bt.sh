#!/bin/bash
# bt.sh NAME SECONDS qemu-args...  : boot trial on a fresh overlay of ntx.raw, report the screen size over time
N=$1; T=$2; shift 2; D=/home/claude/vm/C; cd $D
rm -f $N.qcow2 $N.sock; qemu-img create -q -f qcow2 -F raw -b ${BASE:-/home/claude/images/ntx/ntx.raw} $N.qcow2
qemu-system-i386 -M pc -vga std -display none -rtc base=localtime -boot c -qmp unix:$D/$N.sock,server,nowait -drive file=$N.qcow2,format=qcow2,if=ide,index=0 -nic none "$@" > $N.log 2>&1 &
P=$!; last=
for ((i=0;i<T;i+=5)); do python3 -c "import time; time.sleep(5)"; kill -0 $P 2>/dev/null || { echo "$N: qemu died at ${i}s: $(tail -1 $N.log)"; exit; }
  s=$(python3 /home/claude/sr/qmp.py $D/$N.sock shot $D/$N.png 2>/dev/null); [ "$s" != "$last" ] && echo "$N: ${i}s $s"; last=$s; done
python3 /home/claude/sr/qmp.py $D/$N.sock hmp "info registers" | grep -E "^EIP" ; python3 /home/claude/sr/qmp.py $D/$N.sock quit
