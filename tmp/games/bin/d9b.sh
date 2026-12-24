#!/bin/bash
# scene $1 with: the REXDX before the direct paths (old), the present one (rex), Wine's own (wine)
cd /tmp/games/t; R=/home/claude/wt/games
timeout 100 /tmp/games/bin/wine.sh D9TEST.EXE 'Z:\tmp\games\d9\wine' d3d9.dll $1 >/dev/null 2>&1
[ -f /tmp/games/t/OLDDX.DLL ] && timeout 100 /tmp/games/bin/wine.sh D9TEST.EXE 'Z:\tmp\games\d9\old' OLDDX.DLL $1
grep "^$(printf %2d $1) " /tmp/games/d9/old/D9TEST.TXT
cp $R/bin/x86/REXDX.dll REXDX.DLL; timeout 100 /tmp/games/bin/wine.sh D9TEST.EXE 'Z:\tmp\games\d9\rex' REXDX.DLL $1
grep "^$(printf %2d $1) " /tmp/games/d9/rex/D9TEST.TXT
