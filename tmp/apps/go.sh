#!/bin/bash
# go.sh SECONDS CMDLINE : run traced through REXLDR (T.BAT), wait until the screen rests SECONDS, screenshot s.png
source /tmp/apps/env.sh; S1=$1; shift
$V run "D:\\APPS\\T.BAT $*"; $V change 100 >/dev/null; $V settle $S1 240; $V shot /tmp/apps/s.png >/dev/null
