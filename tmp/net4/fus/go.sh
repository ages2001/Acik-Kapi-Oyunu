cd /home/claude/vm/N || exit 1
source /home/claude/out/me/env.sh
$V q rclick 512 447 wait 6 shot n8.png >/dev/null; $V off | tail -1; I="-i d351.raw@@32256"; mmd $I ::/FUS 2>/dev/null
for f in fusion.dll clr.dll mscoreei.dll msvcr100_clr0400.dll; do mcopy -o $I /tmp/net4/x/$f ::/FUS/; done; mcopy -o $I /tmp/net4/fus/FUS.EXE ::/FUS/; mcopy -o $I /tmp/net4/pw/PW.EXE ::/
printf '@echo off\r\nD:\r\ncd \\FUS\r\nC:\\REXAPPS\\REX\\REXLDR.EXE D:\\FUS\\FUS.EXE > D:\\FUS.TXT\r\n' > /tmp/net4/fus/FUS.BAT; mcopy -o $I /tmp/net4/fus/FUS.BAT ::/
$V deploy | tail -1; $V boot | tail -1; $V run 'D:\FUS.BAT' > /dev/null; python3 -c "import time; time.sleep(60)"; $V shot n8.png > /dev/null; $V get 'D:/FUS.TXT'
