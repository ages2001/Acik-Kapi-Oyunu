# Microsoft's .NET 4.0 setup with its windows on the clean disk with 3.5 SP1
cd /home/claude/vm/N || exit 1
source /home/claude/out/me/env.sh
$V off 2>/dev/null | tail -1; cp --sparse=always /home/claude/vm/base2/w31-net35sp1.raw w31.raw; I="-i d351.raw@@32256"; S="-i w31.raw@@32256"
mdel $I ::/M4.LOG ::/M7.TRC ::/W4.TRC 2>/dev/null; mdeltree $I ::/NST 2>/dev/null
$V deploy | tail -1
printf '@echo off\r\nset TEMP=D:\\TMP\r\nset TMP=D:\\TMP\r\nD:\r\ncd \\NET4\r\nC:\\REXAPPS\\REX\\REXLDR.EXE D:\\NET4\\SETUP.EXE /x86 /x64 /ia64\r\n' > /tmp/net4/UI.BAT; mcopy -o $I /tmp/net4/UI.BAT ::/
$V boot | tail -1; $V run 'D:\UI.BAT' >/dev/null
