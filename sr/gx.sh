#!/bin/bash
# gx.sh SECS COMMAND... : runs a console command line in the running guest (through a batch file on the floppy), waits at most SECS seconds for its end,
# prints its output. env VM; TRACE=1 also a REX trace. Every run has files of its own: D:\X\<n>.TXT (output), D:\X\<n>.TRC (trace), D:\X\<n>.END (written at the end) -
# NT 3.1 writes files lazily, so an old file of the same name would be read again. The number is printed first. SETUP="line" = a batch line before the command (cd, set ...).
V="python3 /home/claude/sr/vm.py"; w=$1; shift; cd "$VM" || exit 1
n=$(( $(cat .gxn 2>/dev/null || echo 100) + 1 )); echo $n > .gxn; T=$(mktemp -d)
{ printf 'D:\r\nif not exist D:\\X\\NUL mkdir D:\\X\r\n'; [ -n "$TRACE" ] && printf 'set REX_TRACE=D:\\X\\%s.TRC\r\n' $n; [ -n "$SETUP" ] && printf '%s\r\n' "$SETUP"; printf '%s > D:\\X\\%s.TXT 2>&1\r\necho end %s > D:\\X\\%s.END\r\nexit\r\n' "$*" $n $n $n; } > $T/X.BAT
$V fl $T/X.BAT > /dev/null; $V run 'A:\X.BAT'; rm -rf "$T"; echo "run $n"; t0=$(date +%s)
while [ $(( $(date +%s) - t0 )) -lt $w ]; do python3 -c "import time; time.sleep(5)"; $V get D:/X/$n.END 2>/dev/null | grep -q "end $n" && { echo "ended after about $(( $(date +%s) - t0 )) s"; break; }; done
$V get D:/X/$n.TXT
