cd /home/claude/vm/N || exit 1
source /home/claude/out/me/env.sh
$V off | tail -1; I="-i d351.raw@@32256"; S="-i w31.raw@@32256"; F="::/WINNT31/MICROS~1.NET/FRAMEW~1"
if [ -z "$KEEP" ]; then cp --sparse=always /home/claude/vm/base2/w31-net35sp1.raw w31.raw; fi
mcopy -o $S /tmp/net4/x/_003_mscoree_dll_x86 ::/WINNT31/SYSTEM32/MSCOREE.DLL; mdeltree $S ::/WINNT31/MICROS~1.NET/ASSEMBLY 2>/dev/null
mdeltree $S $F/V40~1.303 2>/dev/null
python3 /home/claude/sr/tools/lfncp.py w31.raw@@32256 /tmp/net4/fus/t $F/V40~1.303
mattrib $S -h $F/_REXLFN.TXT; mtype $S $F/_REXLFN.TXT > /tmp/net4/fus/s/f.txt; command grep -v "V40~1" /tmp/net4/fus/s/f.txt > /tmp/net4/fus/s/_REXLFN.TXT; printf 'V40~1.303\tv4.0.30319\r\n' >> /tmp/net4/fus/s/_REXLFN.TXT; mcopy -o $S /tmp/net4/fus/s/_REXLFN.TXT $F/
printf '@echo off\r\nC:\r\ncd \\WINNT31\\MICROS~1.NET\\FRAMEW~1\\V40~1.303\r\nset REX_TRACE=D:\\FUS.TRC\r\nC:\\REXAPPS\\REX\\REXLDR.EXE FUS2.EXE accessibility.dll mscorlib.dll > D:\\FUS.TXT\r\n' > /tmp/net4/fus/F6.BAT; mcopy -o $I /tmp/net4/fus/F6.BAT ::/; mdel $I ::/FUS.TRC ::/FUS.TXT 2>/dev/null
$V deploy | tail -1; $V boot | tail -1; $V run 'D:\F6.BAT' >/dev/null; python3 -c "import time; time.sleep(60)"; $V get 'D:/FUS.TXT'; $V get 'D:/FUS.TRC' > /tmp/net4/fus/trc.txt; wc -l /tmp/net4/fus/trc.txt
