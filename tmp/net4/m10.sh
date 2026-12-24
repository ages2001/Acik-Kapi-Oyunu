# netfx_Core in Windows XP mode with REX_TRACE, on the clean disk with 3.5 SP1
cd /home/claude/vm/N || exit 1
source /home/claude/out/me/env.sh
$V off 2>/dev/null | tail -1; cp --sparse=always /home/claude/vm/base2/w31-net35sp1.raw w31.raw; I="-i d351.raw@@32256"; S="-i w31.raw@@32256"
mdeltree $I ::/FUS 2>/dev/null; mdel $I ::/M4.LOG ::/M7.TRC 2>/dev/null
$V deploy | tail -1; mcopy -o $S /tmp/net4/MSIEXEC.RXP ::/REXAPPS/REX/MSI/
printf '@echo off\r\nset TEMP=D:\\TMP\r\nset TMP=D:\\TMP\r\nC:\\REXAPPS\\REX\\REXLDR.EXE D:\\SGT.EXE\r\nC:\\REXAPPS\\REX\\REXLDR.EXE C:\\REXAPPS\\REX\\MSI\\MSIEXEC.EXE /i D:\\NET4\\NETFX_~1.MSI EXTUI=1 /qn /l*v D:\\M4.LOG\r\n' > /tmp/net4/M7.BAT; mcopy -o $I /tmp/net4/M7.BAT ::/
$V boot | tail -1; $V run 'D:\M7.BAT' >/dev/null
