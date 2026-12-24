#!/bin/bash
# mp3t.sh own|wine|add IN.mp3 OUT.wav [args]: MP3TEST under Wine with REX's ACM, Wine's, or REX's driver beside Wine's ACM
M=$1; shift; cd /tmp/games/t
case $M in
own)  WENV=REX_TEST_OWNACM=1 exec /tmp/games/bin/wine.sh MP3TEST.EXE -dll REXSHIM.DLL "$@";;
add)  WOVR="l3codeca.acm=" exec /tmp/games/bin/wine.sh MP3TEST.EXE -dll REXSHIM.DLL "$@";;
wine) exec /tmp/games/bin/wine.sh MP3TEST.EXE "$@";;
esac
