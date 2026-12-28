# pr.sh PROBE.EXE "ARGS" SECONDS OUT.TXT: probe from a floppy through REXLDR in the running guest; picture s3.png; result printed
cd /home/claude/vm/pk; export VM=$PWD V=/home/claude/sr/vm.py MEM=256
printf 'copy A:\\%s D:\\ \r\nD:\\REXAPPS\\REX\\REXLDR.EXE D:\\%s %s\r\n' "$1" "$1" "$2" > P.BAT; printf 'copy D:\\%s A:\\\r\nexit\r\n' "$4" >> P.BAT
python3 $V fl P.BAT "$(find /home/claude/RetroExtender/build/obj/test /home/claude/RetroExtender/bin/x86 -iname "$1" | grep -v x64 | head -1)" >/dev/null; python3 $V run 'cmd /c A:\P.BAT'; python3 -c "import time; time.sleep($3)"; python3 $V shot s3.png >/dev/null; python3 $V flget "$4" | head -${5:-60}
