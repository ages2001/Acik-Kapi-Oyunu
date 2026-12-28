cd /home/claude/vm/pk; export VM=$PWD V=/home/claude/sr/vm.py MEM=256
python3 $V q key ret; timeout 280 python3 $V off || exit 1; bash up.sh || exit 1
for f in REXSHIM.dll REXCORE.dll; do for d in ::/ ::/NT4/; do mcopy -o -i d351.raw@@32256 /home/claude/RetroExtender/bin/x86/$f $d$(echo $f | tr a-z A-Z); done; done
printf 'D:\\REXAPPS\\REX\\REXLDR.EXE D:\\NT4\\REGEDIT.EXE /s D:\\S.REG\r\nD:\\REXAPPS\\REX\\REXLDR.EXE D:\\NT4\\REGEDIT.EXE /e D:\\W.REG "HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon"\r\n' > AA.BAT
mcopy -o -i d351.raw@@32256 AA.BAT /home/claude/RetroExtender/build/obj/test/MIDUP.exe ::/; timeout 280 python3 $V boot | tail -1; python3 -c "import time; time.sleep(${1:-60})"; python3 $V shot s2.png
