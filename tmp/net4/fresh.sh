# a fresh C: with .NET 3.5 SP1, the build of now; then dotNetFx40
cd /home/claude/vm/N || exit 1
source /home/claude/out/me/env.sh
$V off | tail -1; cp --sparse=always /home/claude/vm/base2/w31-net35sp1.raw w31.raw; I="-i d351.raw@@32256"
mdeltree $I ::/FUS 2>/dev/null; mdeltree $I ::/TMP 2>/dev/null; mmd $I ::/TMP
$V deploy | tail -1; $V boot | tail -1
