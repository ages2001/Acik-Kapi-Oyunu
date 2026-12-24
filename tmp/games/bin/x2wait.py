"""x2wait.py REF.png X0 Y0 X1 Y1 SECS [KEY HOLD] : waits until that part of the guest's screen looks like the reference (mean colours of 8x8 blocks), then sends the key at once"""
import sys,subprocess,time
from PIL import Image
import numpy as np
V=['python3','/tmp/games/bin/vm.py']
ref=Image.open(sys.argv[1]).convert('RGB'); b=tuple(int(x) for x in sys.argv[2:6]); end=time.time()+float(sys.argv[6])
f=lambda im: np.asarray(im.crop(b).resize(((b[2]-b[0])//8,(b[3]-b[1])//8),Image.BOX)).astype(float)
r=f(ref); t=time.time()
while time.time()<end:
    subprocess.run(V+['shot','/tmp/games/t/w.png'],capture_output=True)
    d=abs(f(Image.open('/tmp/games/t/w.png').convert('RGB'))-r).mean()
    if d<12:
        if len(sys.argv)>7: subprocess.run(V+['q','hmp','sendkey %s %s'%(sys.argv[7],sys.argv[8])],capture_output=True)
        print('there after %.0f s (difference %.1f)'%(time.time()-t,d)); sys.exit(0)
    time.sleep(0.7)
print('not seen, last difference %.1f'%d); sys.exit(1)
