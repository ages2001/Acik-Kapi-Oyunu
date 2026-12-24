# efrun.sh "keys..." SECS : breakpoints in place, then the keys (waits for an older gdb of mine to end)
export VMN=V MEM=384; source /home/claude/out/me/env.sh; cd /home/claude/vm/V
for i in $(seq 90); do pgrep -f "gdb -q -batch -x /tmp/net4/w/ef.py" >/dev/null || break; python3 -c "import time; time.sleep(1)"; done
rm -f /tmp/net4/w/ef.out; (timeout -s INT $(( $2 + 25 )) gdb -q -batch -x /tmp/net4/w/ef.py > /tmp/net4/w/gdb.log 2>&1 &)
for i in $(seq 60); do [ -s /tmp/net4/w/ef.out ] && break; python3 -c "import time; time.sleep(1)"; done
$V q $1 wait $2 shot /tmp/net4/v18.png | tail -n 1
for i in $(seq 60); do pgrep -f "gdb -q -batch -x /tmp/net4/w/ef.py" >/dev/null || break; python3 -c "import time; time.sleep(1)"; done
bash /tmp/net4/w/nm.sh /tmp/net4/w/ef.out | cut -c1-${3:-300}
