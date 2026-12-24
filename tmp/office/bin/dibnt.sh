#!/bin/bash
# dibnt.sh STEPS : DIBTEST on the running NT 3.1 guest (REXSHIM copied there first), compared with Wine's GDI
source /home/claude/out/office/env.sh; V2="python3 /tmp/office/bin/vm.py"; cd /tmp/office/dt; n=${1:-1500}
$V2 up | tail -1
printf '@echo off\r\ndel C:\\TEMP\\B.TXT\r\nA:\\DIBTEST.EXE C:\\TEMP\\SP.TXT speed C:\\REXAPPS\\REX\\REXSHIM.DLL\r\nA:\\DIBTEST.EXE C:\\TEMP\\B.BIN '$n' C:\\REXAPPS\\REX\\REXSHIM.DLL > C:\\TEMP\\B.TXT\r\necho end >> C:\\TEMP\\B.TXT\r\n' > D1.BAT
$V2 fl DIBTEST.EXE D1.BAT; $V2 run 'A:\D1.BAT'; python3 -c "import time; time.sleep(15)"
for i in $(seq 1 50); do python3 -c "import time; time.sleep(6)"; $V2 get C:/TEMP/B.TXT 2>/dev/null | grep -q end && break; done
python3 -c "import time; time.sleep(30)"      # (NT writes its cache late)
$V2 get C:/TEMP/SP.TXT; $V2 get C:/TEMP/B.BIN b.bin
timeout 250 env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/office/wpfx WINEARCH=win32 DISPLAY=:78 WINEDEBUG=-all WINEDLLOVERRIDES=winebrowser.exe=d /usr/lib/wine/wine DIBTEST.EXE a.bin $n
python3 $REPO/tools/dibcmp.py a.bin b.bin; rm -f a.bin b.bin
