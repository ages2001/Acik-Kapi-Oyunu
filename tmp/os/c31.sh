#!/bin/bash
# c31.sh DIR PROG... : each classic program on NT 3.1 through REX, a picture, then Alt+F4
source /home/claude/out/os/env31.sh; d=$1; shift
for p in "$@"; do $V run "cmd /c D:\\T31.BAT D:\\$d\\$p.EXE" >/dev/null; sleep ${W:-22}; $V shot /tmp/os/c31-$d-$p.png >/dev/null; bash /tmp/os/close31.sh; done
