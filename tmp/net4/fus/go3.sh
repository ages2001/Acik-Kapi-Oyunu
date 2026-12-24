cd /home/claude/vm/N || exit 1
source /home/claude/out/me/env.sh
$V off | tail -1; I="-i d351.raw@@32256"; S="-i w31.raw@@32256"
mtype $S ::/WINNT31/SYSTEM32/_REXLFN.TXT > /tmp/net4/fus/sys.txt; sed 's/MSVCR1~1.DLL|/MSVCR1~1.DLL\t/' /tmp/net4/fus/sys.txt > /tmp/net4/fus/s/_REXLFN.TXT; mattrib $S -h ::/WINNT31/SYSTEM32/_REXLFN.TXT; mcopy -o $S /tmp/net4/fus/s/_REXLFN.TXT ::/WINNT31/SYSTEM32/_REXLFN.TXT; mcopy -o $S /tmp/net4/x/msvcr100_clr0400.dll ::/WINNT31/SYSTEM32/MSVCR1~1.DLL
mdir $S ::/WINNT31/SYSTEM32 | grep MSVCR1
mdeltree $I ::/FUS/_REX 2>/dev/null; mattrib $I -h ::/FUS/_REXLFN.TXT; mdel $I "::/FUS/*.*" 2>/dev/null
for f in fusion.dll clr.dll mscoreei.dll; do mcopy -o $I /tmp/net4/x/$f ::/FUS/; done; mcopy -o $I /tmp/net4/fus/FUS.EXE ::/FUS/
$V deploy | tail -1; $V boot | tail -1
