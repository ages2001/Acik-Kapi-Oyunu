#!/bin/bash
# the overlay on the AHCI controller
VM=/home/claude/vm/os; rm -f $VM/q.sock
exec setsid qemu-system-i386 -M pc -accel tcg,tb-size=160 -m 256 -cpu coreduo -smp 1 -vga std -display none -rtc base=localtime -boot c -qmp unix:$VM/q.sock,server,nowait \
 -device ich9-ahci,id=sc0,addr=0x0a -drive if=none,id=d0,file=/tmp/os/t.qcow2,format=qcow2,cache=unsafe -device ide-hd,drive=d0,bus=sc0.0,cyls=2080,heads=16,secs=63,lcyls=520,lheads=64,lsecs=63,bootindex=1 \
 -drive id=cd,if=none,media=cdrom,readonly=on -device ide-cd,drive=cd,bus=sc0.1 -nic none </dev/null >$VM/qemu.log 2>&1
