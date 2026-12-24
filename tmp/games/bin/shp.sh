#!/bin/bash
# shp.sh rex|wine [SCENE] : SHDTEST under Wine -> /tmp/games/shp/{rex,wine}
mkdir -p /tmp/games/shp/rex /tmp/games/shp/wine; cd /tmp/games/shp; cp /home/claude/wt/games/build/obj/test/SHDTEST.exe .
if [ $1 = wine ]; then /tmp/games/bin/sys32.sh wine; timeout ${T:-200} nice -n 10 /tmp/games/bin/wine.sh SHDTEST.exe 'Z:\tmp\games\shp\wine' - $2
else cp /home/claude/wt/games/bin/x86/REXDX.dll REXDX.DLL; rm -f tr.txt; WENV="REX_TRACE=Z:\\tmp\\games\\shp\\tr.txt $XENV" timeout ${T:-200} nice -n 10 /tmp/games/bin/wine.sh SHDTEST.exe 'Z:\tmp\games\shp\rex' REXDX.DLL $2; fi
echo "exit $?"; cat $1/SHTEST.TXT; [ $1 = rex ] && grep -v "frames in" tr.txt | tail -12
