#!/bin/bash
# the overlay on IDE as before, the AMD SCSI controller beside it (for the driver installation)
VM=/home/claude/vm/os; rm -f $VM/q.sock
exec setsid qemu-system-i386 -M pc -accel tcg,tb-size=160 -m 256 -cpu coreduo -smp 1 -vga std -display none -rtc base=localtime -boot c -qmp unix:$VM/q.sock,server,nowait \
 -drive file=/tmp/os/t.qcow2,format=qcow2,if=ide,index=0,cache=unsafe -device am53c974,id=sc0,addr=0x0a \
 -drive id=cd,if=none,media=cdrom,readonly=on -device scsi-cd,drive=cd,bus=sc0.0,scsi-id=3 -nic none </dev/null >$VM/qemu.log 2>&1
