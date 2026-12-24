#!/bin/bash
# gdet.sh ENVFILE : removes what gdb left in the guest and lets it run
source $1; $V q hmp "gdbserver tcp:127.0.0.1:12399" >/dev/null
timeout 10 gdb -q -batch -ex "set architecture i386" -ex "target remote 127.0.0.1:12399" -ex detach < /dev/null 2>&1 | tail -1
$V q hmp "gdbserver none" >/dev/null; $V q hmp cont >/dev/null
