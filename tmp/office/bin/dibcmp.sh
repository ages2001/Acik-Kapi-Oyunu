#!/bin/bash
# dibcmp.sh STEPS : DIBTEST with Wine's GDI and with REXSHIM's emulation, compared
cd /tmp/office/dt; cp /home/claude/wt/office/bin/x86/REXSHIM.dll REXSHIM.DLL; E="env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/office/wpfx WINEARCH=win32 DISPLAY=:78 WINEDEBUG=-all WINEDLLOVERRIDES=winebrowser.exe=d"
timeout 250 $E /usr/lib/wine/wine DIBTEST.EXE a.bin $1; timeout 250 $E REX_TEST_NODIBSEC=1 /usr/lib/wine/wine DIBTEST.EXE b.bin $1 REXSHIM.DLL; python3 /home/claude/wt/office/tools/dibcmp.py a.bin b.bin
