#!/bin/bash
# seen.sh SECS [REF.png] : waits until the guest's screen is no longer NT 3.1's bare desktop (at most SECS), then 15 s more. env VM
V="python3 /home/claude/sr/vm.py"; cd "$VM"; t0=$(date +%s)
while [ $(( $(date +%s) - t0 )) -lt $1 ]; do $V shot n.png > /dev/null
python3 -I - "$VM/n.png" "${2:-/home/claude/sr/ref/desk31.png}" <<'PY' && { echo "seen after $(( $(date +%s) - t0 )) s"; python3 -c "import time; time.sleep(15)"; $V shot n.png; exit 0; }
import sys
from PIL import Image, ImageChops
a=Image.open(sys.argv[1]).convert('RGB'); r=Image.open(sys.argv[2]).convert('RGB')
if a.size!=r.size: sys.exit(0)
a.paste(0,(440,240,500,290)); r.paste(0,(440,240,500,290))
h=ImageChops.difference(a,r).convert('L').point(lambda v:255 if v>24 else 0).histogram()[255]/float(a.size[0]*a.size[1])
sys.exit(0 if h>0.05 else 1)
PY
python3 -c "import time; time.sleep(8)"; done; echo "nothing new on the screen after $1 s"
