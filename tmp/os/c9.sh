#!/bin/bash
# c9.sh ENV PRE DIR PROG... : each program on Windows 9x / NT 4.0 / 2000 through REX, a picture /tmp/os/PRE-DIR-PROG.png, then closed
source $1; PRE=$2; d=$3; shift 3
for p in "$@"; do $V run "${RUNP:-C:\\REXAPPS\\REX\\REXLDR.EXE }C:\\$d\\$p.EXE" >/dev/null; sleep ${W:-20}; n=${p##*\\}; $V shot /tmp/os/$PRE-$d-$n.png >/dev/null
  $V q key alt-f4 wait 1 key n wait 1 key esc wait 1 >/dev/null; done
