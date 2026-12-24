#!/bin/bash
# vmem.sh : address space and memory of my gl3test under Wine, every second
for i in $(seq 1 ${1:-20}); do for p in $(pgrep -f 'gl3test.exe'); do tr '\0' '\n' < /proc/$p/environ 2>/dev/null | grep -q "WINEPREFIX=/tmp/java/wpfx" && grep -E "VmSize|VmRSS|VmData" /proc/$p/status | tr -s '\n\t ' ' '; done; echo; python3 -c "import time; time.sleep(1)"; done
