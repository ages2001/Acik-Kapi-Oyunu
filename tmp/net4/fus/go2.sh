cd /home/claude/vm/N || exit 1
source /home/claude/out/me/env.sh
$V off | tail -1; I="-i d351.raw@@32256"
printf 'MSVCR1~1.DLL\tmsvcr100_clr0400.dll\r\n' > /tmp/net4/fus/_REXLFN.TXT
mdeltree $I ::/FUS/_REX 2>/dev/null; mdel $I "::/FUS/*.*" 2>/dev/null; mcopy -o $I /tmp/net4/fus/_REXLFN.TXT ::/FUS/
for f in fusion.dll clr.dll mscoreei.dll msvcr100_clr0400.dll; do mcopy -o $I /tmp/net4/x/$f ::/FUS/; done; mcopy -o $I /tmp/net4/fus/FUS.EXE ::/FUS/
$V boot | tail -1
