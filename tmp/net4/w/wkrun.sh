# wkrun.sh "keys" SECS   (WK, N in the environment)
export VMN=V MEM=384; source /home/claude/out/me/env.sh; cd /home/claude/vm/V
rm -f /tmp/net4/w/wk.out; $V q hmp "gdbserver none" >/dev/null; $V q hmp "gdbserver unix:/home/claude/vm/V/gdb.sock,server,nowait" >/dev/null
(timeout -s INT -k 10 $(( $2 + 20 )) gdb -q -batch -x ${PYS:-/tmp/net4/w/wk.py} > /tmp/net4/w/gdb.log 2>&1 &)
for i in $(seq 60); do [ -s /tmp/net4/w/wk.out ] && break; python3 -c "import time; time.sleep(1)"; done
$V q $1 wait $2 shot /tmp/net4/v18.png | tail -n 1
for i in $(seq 40); do pgrep -f "gdb -q -batch -x /tmp/net4/w" >/dev/null || break; python3 -c "import time; time.sleep(1)"; done
$V q hmp "gdbserver none" >/dev/null; wc -l /tmp/net4/w/wk.out
