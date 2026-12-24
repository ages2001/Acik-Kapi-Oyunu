#!/bin/bash
# x2in.sh NAME [ENV...] : the XXL 2 demo under Wine with REXDX as far as the level (no key pressed there); stays running
N=$1; shift; source /tmp/games/bin/v.sh; /tmp/games/bin/wkill.sh >/dev/null 2>&1
(XENV="$*" T=${T:-300} EXE="explorer /desktop=x2,1024x768 XXL2DEMO.exe" setsid /tmp/games/bin/x2w.sh ${DX:-rex} 1 >/dev/null 2>&1 &)
python3 -c "import time; time.sleep(8)"; timeout 250 python3 - <<'P'
import sys
sys.argv=['x2auto.py','200','wine','0']
src=open('/tmp/games/bin/x2auto.py').read()
src=src.replace("while time.time()-T0<float(sys.argv[1]):\n","import re\ndef inlevel():\n    try: t=open('/tmp/games/w/x2tr.txt',errors='replace').read()\n    except OSError: return False\n    m=re.findall(r'(\\d+) primitives',t); return bool(m) and int(m[-1])>5000\nwhile time.time()-T0<float(sys.argv[1]) and not inlevel():\n",1)
exec(compile(src,'x2auto','exec'))
P
tail -1 /tmp/games/t/x2autow.log
