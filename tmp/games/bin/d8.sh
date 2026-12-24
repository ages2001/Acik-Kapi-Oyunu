#!/bin/bash
# d8.sh 8|9 wine|rex [SCENE] : D8TEST / D9TEST under Wine with Wine's own or REXDX -> /tmp/games/dN/{wine,rex}
N=$1; K=$2; S=$3; mkdir -p /tmp/games/d$N/wine /tmp/games/d$N/rex; cd /tmp/games/t; R=/home/claude/wt/games
cp $R/build/obj/test/D${N}TEST.exe D${N}TEST.EXE
if [ $K = wine ]; then /tmp/games/bin/sys32.sh wine; timeout ${T:-250} nice -n 10 /tmp/games/bin/wine.sh D${N}TEST.EXE "Z:\\tmp\\games\\d$N\\wine" - $S
else cp $R/bin/x86/REXDX.dll REXDX.DLL; rm -f /tmp/games/d$N/tr.txt; WENV="REX_TRACE=Z:\\tmp\\games\\d$N\\tr.txt $XENV" timeout ${T:-250} nice -n 10 /tmp/games/bin/wine.sh D${N}TEST.EXE "Z:\\tmp\\games\\d$N\\rex" REXDX.DLL $S; fi
echo "exit $?"; [ -z "$S" ] && cat /tmp/games/d$N/$K/D${N}TEST.TXT
