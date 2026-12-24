#!/bin/bash
# after a killed debugger: remove its breakpoints and let the guest run
source /tmp/games/bin/v.sh
timeout 20 gdb -q -batch -ex "set architecture i386" -ex "target remote $VM/gdb.sock" -ex "detach" >/dev/null 2>&1
$V q hmp "info status"
