#!/bin/bash
# trial boot of the overlay on the AMD SCSI controller
VM=/home/claude/vm/os; rm -f $VM/q.sock
exec setsid qemu-system-i386 -M pc -accel tcg,tb-size=160 -m 256 -cpu coreduo -smp 1 -vga std -display none -rtc base=localtime -boot c -qmp unix:$VM/q.sock,server,nowait \
 -device am53c974,id=sc0,addr=0x0a -drive if=none,id=d0,file=${1:-/tmp/os/t.qcow2},format=${2:-qcow2},cache=unsafe -device scsi-hd,drive=d0,bus=sc0.0,scsi-id=0,lcyls=520,lheads=64,lsecs=63,bootindex=1 \
 -drive id=cd,if=none,media=cdrom,readonly=on -device scsi-cd,drive=cd,bus=sc0.0,scsi-id=3 -nic none </dev/null >$VM/qemu.log 2>&1
