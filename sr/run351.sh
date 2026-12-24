#!/bin/bash
# run351.sh [extra qemu args] : boot the NT 3.51 work disk (vm/C/w351.raw), QMP socket vm/C/q.sock
D=/home/claude/vm/C; rm -f $D/q.sock
nohup qemu-system-i386 -M pc -m ${MEM:-256} -cpu ${CPU:-coreduo} -smp 1 -vga ${VGA:-std} -display none -rtc base=localtime -icount shift=auto -boot c \
  -qmp unix:$D/q.sock,server,nowait -drive file=$D/${DISK:-w351.raw},format=raw,if=ide,index=0 ${NET:--nic none} "$@" > $D/qemu.log 2>&1 &
echo $! > $D/q.pid
