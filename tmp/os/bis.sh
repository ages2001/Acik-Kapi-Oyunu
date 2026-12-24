# bis.sh COMMIT OUT.png SECS: REX of that state in the running NT 3.1, WinRAR
source /home/claude/out/os/env31.sh; mkdir -p /tmp/os/bis/bin/x86
for f in REXSHIM.dll REXCORE.dll REXLDR.exe REXRUND.exe; do git -C /home/claude/wt/os show $1:bin/x86/$f > /tmp/os/bis/bin/x86/$f || exit 1; done
REPO=/tmp/os/bis timeout 100 $V up | tail -1; $V fl /tmp/os/T31.BAT; $V run 'A:\T31.BAT C:\PROGRA~1\WINRAR\WINRAR.EXE'; sleep ${3:-60}; $V q rclick 320 441 wait 5 shot $2
