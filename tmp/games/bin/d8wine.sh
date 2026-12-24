#!/bin/bash
# the remaining scenes with Wine's own d3d8, one by one (slow: Mesa's software renderer)
cd /tmp/games/t; for s in 13 14 15 16 17 18 19 20 21 22 23; do timeout 280 nice -n 15 /tmp/games/bin/wine.sh D8TEST.EXE 'Z:\tmp\games\d8\wine' - $s; echo "$s: $? $(grep "^$(printf %2d $s) " /tmp/games/d8/wine/D8TEST.TXT)" >> /tmp/games/d8/wine.log; done; echo done >> /tmp/games/d8/wine.log
