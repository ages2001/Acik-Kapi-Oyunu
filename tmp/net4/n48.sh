cd /home/claude/vm/N || exit 1
source /home/claude/out/me/env.sh
$V off 2>/dev/null | tail -1; cp --sparse=always /home/claude/vm/base2/w31.raw w31.raw; I="-i d351.raw@@32256"
mdeltree $I ::/NET48; python3 /home/claude/sr/tools/lfncp.py d351.raw@@32256 /tmp/net48/s ::/NET48
$V deploy | tail -1
printf '@echo off\r\nset TEMP=D:\\TMP\r\nset TMP=D:\\TMP\r\nD:\r\ncd \\NET48\r\nC:\\REXAPPS\\REX\\REXLDR.EXE D:\\NET48\\SETUP.EXE /x86 /x64\r\n' > /tmp/net4/U48.BAT; mcopy -o $I /tmp/net4/U48.BAT ::/
$V boot | tail -1; $V run 'D:\U48.BAT' >/dev/null
