#!/bin/bash
# seq.sh "action" ... : each action is a `vm.py q` command ("rclick X Y", "key ret", "type 'x'", "wait N") or "-" (nothing);
# after each the screen settles (REST, default 3 s, at most MAXW, default 60) and is photographed; all pictures on /tmp/apps/seq.png (2 per row)
source /tmp/apps/env.sh; n=0; rm -f /tmp/apps/seq_*.png
for a in "$@"; do n=$((n+1)); [ "$a" = "-" ] || eval "$V q $a" >/dev/null; [ -n "$CH" ] && $V change $CH >/dev/null; $V settle ${REST:-3} ${MAXW:-60} >/dev/null; $V shot /tmp/apps/seq_$n.png >/dev/null; done
python3 - $n <<'P'
import sys
from PIL import Image
n=int(sys.argv[1]); ims=[Image.open('/tmp/apps/seq_%d.png'%(i+1)) for i in range(n)]
w,h=ims[0].size; c=1 if n==1 else 2; W=Image.new('RGB',(w*c+4*(c-1),(h+4)*((n+c-1)//c)),(255,0,255))
for i,m in enumerate(ims): W.paste(m,((i%c)*(w+4),(i//c)*(h+4)))
W.save('/tmp/apps/seq.png')
P
