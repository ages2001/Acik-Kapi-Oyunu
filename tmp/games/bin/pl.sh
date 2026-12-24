#!/bin/bash
# pl.sh FILE.RXC DLL|wine NAME [ROUNDS] : D9PLAY under Wine with REXDX (a file) or Wine's own; ab/NAME.BMP, .TXT
cd /tmp/games/ab; rm -f $3.BMP $3.TXT; [ -s "$1" ] || { echo "$1: no such recording"; exit 1; }; cp /home/claude/wt/games/build/obj/test/D9PLAY.exe .; F=$1; N=$3; R=${4:-12}
if [ $2 = wine ]; then /tmp/games/bin/sys32.sh wine; timeout 280 /tmp/games/bin/wine.sh D9PLAY.exe "Z:${F//\//\\}" $N.BMP - $R; else cp $2 RX_$N.DLL; timeout 280 /tmp/games/bin/wine.sh D9PLAY.exe "Z:${F//\//\\}" $N.BMP RX_$N.DLL $R; rm -f RX_$N.DLL; fi
echo "$N: exit $?  $(tail -2 $N.TXT | tr '\n' ' ')"
