#!/bin/bash
# act.sh PROGRAM-PATH TITLEX : start a program through T.BAT and wait until it has the active title bar
source /tmp/apps/env.sh; $V run "D:\\APPS\\DT.BAT"; $V settle 2 20 >/dev/null; $V run "D:\\APPS\\T.BAT $1"
