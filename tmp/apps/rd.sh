#!/bin/bash
# rd.sh [boot args] : shut the guest down, deploy the build, start again
source /tmp/apps/env.sh; $V off >/dev/null; $V boot deploy gdb "$@" 2>&1 | tail -1; $V run 'D:\APPS\DT.BAT' ; $V settle 2 20 >/dev/null
