#!/bin/bash
# deploy31.sh : (NT VM off) copy REXCORE/REXSHIM/REXLDR/REXUNI into the NT 3.1 disk's C:\REXAPPS\REX
cd /home/claude/vm/C
if pgrep -f "file=/home/claude/vm/C/w" >/dev/null; then bash /home/claude/sr/off.sh 20 >/dev/null 2>&1; python3 -c "import time; time.sleep(4)"; fi
if pgrep -f "file=/home/claude/vm/C/w" >/dev/null; then echo "VM STILL RUNNING - not copying"; exit 1; fi
# the guest keeps local time (UTC+3): file times as the guest sees them, so REXLDR renews older copies
export TZ=Europe/Istanbul
O=w31.raw@@$((63*512)); B=/home/claude/RetroExtender/bin/x86
mcopy -o -i $O $B/REXCORE.dll ::/REXAPPS/REX/REXCORE.DLL && mcopy -o -i $O $B/REXSHIM.dll ::/REXAPPS/REX/REXSHIM.DLL && mcopy -o -i $O $B/REXLDR.exe ::/REXAPPS/REX/REXLDR.EXE && mcopy -o -i $O $B/REXUNI.dll ::/REXAPPS/REX/REXUNI.DLL && mcopy -o -i $O $B/REXK.SYS ::/REXAPPS/REX/REXK.SYS && mcopy -o -i $O $B/REXRUND.exe ::/REXAPPS/REX/REXRUND.EXE && mcopy -o -i $O /home/claude/RetroExtender/runtime/rosrt/comctl32.dll ::/REXAPPS/REX/ROSRT/COMCTL32.DLL && echo copied
# the ReactOS originals and the Windows Installer (own folder)
R=/home/claude/RetroExtender/runtime/rosrt
for f in $(cd $R; ls *.dll); do mcopy -o -i $O $R/$f ::/REXAPPS/REX/ROSRT/${f^^}; done
mdir -i $O ::/REXAPPS/REX/MSI >/dev/null 2>&1 || mmd -i $O ::/REXAPPS/REX/MSI
mcopy -o -i $O $R/msiexec.exe ::/REXAPPS/REX/MSI/MSIEXEC.EXE && echo rosrt
