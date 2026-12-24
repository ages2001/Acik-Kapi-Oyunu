#!/bin/bash
# ddw.sh wine|rex [parts]: DDWTEST under Wine with Wine's ddraw or REXDX, results in /tmp/games/dd/<which>
K=$1; shift; cd /tmp/games/t; D='REXDX.DLL'; [ $K = wine ] && D=ddraw.dll
REXD=""; [ $K = rex ] && export WENV="REX_TRACE=Z:\\tmp\\games\\dd\\rex\\TR.TXT"
exec timeout ${T:-200} /tmp/games/bin/wine.sh DDWTEST.EXE "Z:\\tmp\\games\\dd\\$K" $D "$@"
