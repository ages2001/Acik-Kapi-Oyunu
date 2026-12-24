#!/bin/bash
# deploy351.sh : shut the NT 3.51 VM down (if running), copy REXCORE/REXSHIM/REXLDR into C:\REXAPPS\REX
cd /home/claude/vm/C
if pgrep -f "file=/home/claude/vm/C/w351.raw" >/dev/null; then
  python3 /home/claude/sr/qmp.py q.sock key ret wait 2 >/dev/null 2>&1
  bash /home/claude/sr/off.sh 20 >/dev/null 2>&1; python3 -c "import time; time.sleep(4)"
fi
if pgrep -f "file=/home/claude/vm/C/w351.raw" >/dev/null; then echo "VM STILL RUNNING - not copying"; exit 1; fi
O=w351.raw@@$((63*512)); B=/home/claude/RetroExtender/bin/x86
mcopy -o -i $O $B/REXCORE.dll ::/REXAPPS/REX/REXCORE.DLL && mcopy -o -i $O $B/REXSHIM.dll ::/REXAPPS/REX/REXSHIM.DLL && mcopy -o -i $O $B/REXLDR.exe ::/REXAPPS/REX/REXLDR.EXE && echo copied
