#!/bin/bash
# ends my own debugger (gdb on my VM) cleanly: SIGINT makes ntg.py detach
for p in $(pgrep -f "^gdb .*/tmp/office/bin/ntg.py"); do kill -INT $p; done
for i in 1 2 3 4 5 6 7 8 9 10; do pgrep -f "^gdb .*/tmp/office/bin/ntg.py" >/dev/null || break; python3 -c "import time; time.sleep(1)"; done
pgrep -f "^gdb .*/tmp/office/bin/ntg.py" && { pkill -f "^gdb .*/tmp/office/bin/ntg.py"; python3 -c "import time; time.sleep(1)"; }
VM=/home/claude/vm/office python3 /home/claude/sr/qmp.py /home/claude/vm/office/q.sock hmp "info status"
