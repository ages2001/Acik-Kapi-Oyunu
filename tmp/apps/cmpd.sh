source /tmp/apps/env.sh; $V shot /tmp/apps/s2.png >/dev/null; python3 -c "
from PIL import Image
import numpy as np
a=Image.open('/tmp/apps/s2.png').convert('RGB').crop((325,241,640,300)); b=Image.open('/home/claude/sr/ref/desk31.png').convert('RGB'); b=b.crop((325,241,640,300)) if b.size==(640,480) else b
d=np.abs(np.asarray(a,int)-np.asarray(b,int)).sum(axis=2); print((d>0).mean())"
