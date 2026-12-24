#!/bin/bash
# sys32.sh rex|wine : the DirectX DLLs in my Wine prefix's system32 are REXDX, or Wine's own again
S=/tmp/games/wpfx/drive_c/windows/system32; B=/tmp/games/w/sys; mkdir -p $B
for d in ddraw dsound dinput dinput8 d3d8 d3d9; do [ -f $B/$d.dll ] || cp $S/$d.dll $B/$d.dll; if [ "$1" = rex ]; then cp /home/claude/wt/games/bin/x86/REXDX.dll $S/$d.dll; else cp $B/$d.dll $S/$d.dll; fi; done
