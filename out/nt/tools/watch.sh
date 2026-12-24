#!/bin/bash
# watch.sh [OUT] : (VM on) every exception and process end of every process, to OUT (default /tmp/nt/exc-all.out), until the VM stops
source /home/claude/out/nt/env.sh; S=$(cat $VM/SYS)
$V q hmp "gdbserver none" >/dev/null 2>&1; $V q hmp "gdbserver unix:$VM/$S/gdb.sock,server=on,wait=off" >/dev/null 2>&1
GVM=$VM/$S PN= MODE=exc OUT=${1:-/tmp/nt/exc-all.out} MAXN=100000 setsid nohup timeout 7000 gdb -q -batch -x /home/claude/out/nt/tools/ntgx.py > /tmp/nt/gdb.log 2>&1 &
