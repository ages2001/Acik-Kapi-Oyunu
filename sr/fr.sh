#!/bin/bash
# fr.sh DIR EXE [ARG...] : runs a test program in the guest from D:\DIR (copied through the floppy), output to D:\DIR\OUT.TXT, trace TR.TXT; the console closes itself
# env VM; WAIT=seconds to wait (default 30); prints OUT.TXT; FILES="more files"
V="python3 /home/claude/sr/vm.py"; d=$1; e=$2; shift 2; b=$(basename "$e" | tr a-z A-Z); T=$(mktemp -d)
printf 'set REX_TRACE=D:\\%s\\TR.TXT\r\nD:\r\nmkdir \\%s\r\ncd \\%s\r\ndel OUT.TXT\r\ncopy A:\\*.* D:\\%s\r\nC:\\REXAPPS\\REX\\REXLDR.EXE D:\\%s\\%s %s > D:\\%s\\OUT.TXT 2>&1\r\nexit\r\n' $d $d $d $d $d "$b" "$*" $d > $T/R.BAT
cd "$VM"; $V fl $T/R.BAT "$e" $FILES > /dev/null; $V run 'A:\R.BAT'
n=0; while [ $n -lt ${WAIT:-30} ]; do python3 -c "import time; time.sleep(5)"; n=$((n+5)); done
$V get "D:/$d/OUT.TXT"; rm -rf "$T"
