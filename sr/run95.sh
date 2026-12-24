#!/bin/bash
# run95.sh [extra qemu args] : boot the Windows 95 work disk (vm/A/w95.raw, on IDE), QMP socket vm/A/q.sock
D=/home/claude/vm/A; rm -f $D/q.sock
nohup qemu-system-i386 -M pc -m ${MEM:-256} -cpu ${CPU:-coreduo} -smp 1 -vga std -display none -rtc base=localtime -boot c \
  -qmp unix:$D/q.sock,server,nowait -drive file=$D/${DISK:-w95.raw},format=raw,if=ide,index=0 ${NET:--nic none} "$@" > $D/qemu.log 2>&1 &
echo $! > $D/q.pid
