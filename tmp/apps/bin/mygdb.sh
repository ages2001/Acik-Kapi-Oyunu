#!/bin/bash
# mygdb.sh stop : end only the debugger that my own scripts started (its PID is kept in /tmp/apps/mygdb.pid)
f=/tmp/apps/mygdb.pid; [ -f $f ] || exit 0; p=$(cat $f)
if [ -n "$p" ] && tr '\0' ' ' < /proc/$p/cmdline 2>/dev/null | grep -q "gdb -q -batch"; then kill -INT $p; for i in 1 2 3 4 5; do [ -d /proc/$p ] || break; sleep 1; done; [ -d /proc/$p ] && kill $p; fi; rm -f $f
