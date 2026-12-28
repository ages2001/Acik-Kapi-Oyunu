# go.sh PROGRAM SECONDS: new REXSHIM into the VM, boot, program with a trace, picture s2.png, trace /tmp/net4/ef.txt
cd /home/claude/vm/pk; export VM=$PWD V=/home/claude/sr/vm.py MEM=256
python3 $V state | grep -q running && { python3 $V q key ret >/dev/null; timeout 280 python3 $V off || exit 1; }
bash up.sh || exit 1
for f in REXSHIM.DLL REXCORE.DLL EF.TXT EL.TXT; do mdel -i d351.raw@@32256 ::/$f 2>/dev/null; done
python3 $V boot | tail -1
printf 'set REX_TRACE=D:\\EF.TXT\r\nD:\\REXAPPS\\REX\\REXLDR.EXE %s\r\ncopy D:\\EF.TXT A:\\\r\nexit\r\n' "$1" > E.BAT; python3 $V fl E.BAT
python3 $V run 'cmd /c A:\E.BAT'; python3 -c "import time; time.sleep($2)"; python3 $V shot s2.png
