#!/bin/bash
# shp8.sh rex|wine [SCENE] : SH8TEST (Direct3D 8) under Wine -> /tmp/games/shp/{rex,wine}
cd /tmp/games/shp; cp /home/claude/wt/games/build/obj/test/SH8TEST.exe .
if [ $1 = wine ]; then /tmp/games/bin/sys32.sh wine; timeout ${T:-200} nice -n 10 /tmp/games/bin/wine.sh SH8TEST.exe 'Z:\tmp\games\shp\wine' - $2
else cp /home/claude/wt/games/bin/x86/REXDX.dll REXDX8.DLL; WENV="REX_TRACE=Z:\\tmp\\games\\shp\\tr8.txt $XENV" timeout ${T:-200} nice -n 10 /tmp/games/bin/wine.sh SH8TEST.exe 'Z:\tmp\games\shp\rex' REXDX8.DLL $2; fi
echo "exit $?"; cat $1/S8TEST.TXT
