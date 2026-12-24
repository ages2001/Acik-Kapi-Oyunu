#!/bin/bash
# dibfew.sh STEPS : DIBTEST "few" (sections of 16 and 256 colours) with Wine's GDI and with REXSHIM's emulation
cd /tmp/office/dt; cp /home/claude/wt/office/bin/x86/REXSHIM.dll REXSHIM.DLL; E="env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/office/wpfx WINEARCH=win32 DISPLAY=:78 WINEDEBUG=-all WINEDLLOVERRIDES=winebrowser.exe=d"
timeout 250 $E nice -n 10 /usr/lib/wine/wine DIBTEST.EXE a.bin $1 - few; timeout 250 $E REX_TEST_NODIBSEC=1 nice -n 10 /usr/lib/wine/wine DIBTEST.EXE b.bin $1 REXSHIM.DLL few; python3 /home/claude/wt/office/tools/dibcmp.py a.bin b.bin 4
