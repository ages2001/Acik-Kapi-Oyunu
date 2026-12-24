cd /home/claude/vm/N || exit 1
source /home/claude/out/me/env.sh
$V off | tail -1; cp --sparse=always /home/claude/vm/base2/w31-net35sp1.raw w31.raw; I="-i d351.raw@@32256"; S="-i w31.raw@@32256"
mdel $I ::/M4.LOG ::/M5.LOG ::/M4.TXT ::/M5.TXT 2>/dev/null; mcopy -o $I /tmp/net4/ls/LS.EXE ::/
$V deploy | tail -1
mtype $S ::/REXAPPS/REX/MSI/MSIEXEC.RXP; mtype $S ::/REXAPPS/REX/MSI/MSIEXEC.RXP | sed 's/WIN7/WINXP/' > /tmp/net4/MSIEXEC.RXP; mcopy -o $S /tmp/net4/MSIEXEC.RXP ::/REXAPPS/REX/MSI/; mtype $S ::/REXAPPS/REX/MSI/MSIEXEC.RXP
$V boot | tail -1; $V rex 'D:\LS.EXE' > /dev/null; python3 -c "import time; time.sleep(40)"; $V get 'D:/LS.TXT'; $V run 'D:\M4.BAT' >/dev/null
