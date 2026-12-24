cd /home/claude/vm/N || exit 1
source /home/claude/out/me/env.sh
$V off | tail -1; I="-i d351.raw@@32256"; S="-i w31.raw@@32256"
mcopy -o $S /tmp/net4/x/_003_mscoree_dll_x86 ::/WINNT31/SYSTEM32/MSCOREE.DLL; mdeltree $S ::/WINNT31/MICROS~1.NET/ASSEMBLY 2>/dev/null; mdeltree $I ::/FUS 2>/dev/null; rm -rf /tmp/net4/fus/t; mkdir /tmp/net4/fus/t; for f in fusion.dll clr.dll mscoreei.dll msvcr100_clr0400.dll; do ln /tmp/net4/x/$f /tmp/net4/fus/t/$f; done; ln /tmp/net4/x/mscorlib_dll_x86 /tmp/net4/fus/t/mscorlib.dll; ln /tmp/net4/x/accessibility_dll_x86 /tmp/net4/fus/t/accessibility.dll; for n in idna nfc nfd nfkc nfkd; do ln /tmp/net4/x/norm${n}_nlp_x86 /tmp/net4/fus/t/norm$n.nlp; done; cp /tmp/net4/fus/FUS2.EXE /tmp/net4/fus/t/
printf '[RetroExtender]\r\nAutoRedirect=1\r\nForceCore=1\r\nCompatMode=WINXP\r\n' > /tmp/net4/fus/t/FUS2.RXP
python3 /home/claude/sr/tools/lfncp.py d351.raw@@32256 /tmp/net4/fus/t ::/FUS
printf '@echo off\r\nD:\r\ncd \\FUS\r\nset REX_TRACE=D:\\FUS.TRC\r\nC:\\REXAPPS\\REX\\REXLDR.EXE D:\\FUS\\FUS2.EXE accessibility.dll mscorlib.dll > D:\\FUS.TXT\r\n' > /tmp/net4/fus/F3.BAT; mcopy -o $I /tmp/net4/fus/F3.BAT ::/; mdel $I ::/FUS.TRC ::/FUS.TXT 2>/dev/null
$V deploy | tail -1; $V boot | tail -1; $V run 'D:\F3.BAT' >/dev/null; python3 -c "import time; time.sleep(100)"; $V get 'D:/FUS.TXT'; $V get 'D:/FUS.TRC' > /tmp/net4/fus/trc.txt; wc -l /tmp/net4/fus/trc.txt; $V get 'D:/FUS/FUS2.RXP'
