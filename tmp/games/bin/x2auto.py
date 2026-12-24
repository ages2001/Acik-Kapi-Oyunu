"""x2auto.py SECS : plays the XXL 2 demo's menus in the guest as far as the level; what it sees and does goes to x2auto.log, pictures to shots/"""
import subprocess,time,sys
from PIL import Image
import numpy as np
V=['python3','/tmp/games/bin/vm.py']; T0=time.time(); S='/tmp/games/shots/'
def load(p,sz=(640,480)):
    im=Image.open(p).convert('RGB')
    if im.size==(1024,768): im=im.crop((0,0,800,600))
    return im.resize(sz,Image.BOX) if im.size!=sz else im
def f(im,b): return np.asarray(im.crop(b).resize(((b[2]-b[0])//8,(b[3]-b[1])//8),Image.BOX)).astype(float)
R=[('language',load('/tmp/games/w/l1.png'),(150,170,490,300),['ret']),('title',load(S+'x2a3.png'),(0,0,640,160),['ret']),('menu',load(S+'x2menu.png'),(120,100,520,360),['ret']),
   ('chapters',load('/tmp/games/w/m2.png'),(40,90,600,330),['ret']),('skip?',load('/tmp/games/w/m3.png'),(48,212,596,262),['up','ret'])]
W=len(sys.argv)>2 and sys.argv[2]=='wine'
def shot():
    if W:
        subprocess.run(['import','-window','root','/tmp/games/w/w.png'],env={'DISPLAY':':81','PATH':'/usr/bin:/bin'}); return load('/tmp/games/w/w.png')
    subprocess.run(V+['shot','/tmp/games/t/w.png'],capture_output=True); return Image.open('/tmp/games/t/w.png').convert('RGB')
def key(k):
    if W: subprocess.run(['/tmp/games/bin/wk.sh',{'ret':'Return','esc':'Escape','up':'Up'}[k]+':0.3']); return
    subprocess.run(V+['q','hmp','sendkey %s 1200'%k],capture_output=True)
log=open('/tmp/games/t/x2auto%s.log'%('w' if W else ''),'w',buffering=1); last=time.time(); level=False; n=0; stage=0
while time.time()-T0<float(sys.argv[1]):
    im=shot(); hit=None
    for nm,ref,b,act in R:
        d=abs(f(im,b)-f(ref,b)).mean()
        if d<16: hit=(nm,d,act); break
    t=time.time()-T0
    if hit:
        n+=1; im.save(S+('w' if W else '')+'auto%02d_%s.png'%(n,hit[0].strip('?'))); print('%4.0f s  %s (difference %.1f)'%(t,hit[0],hit[1]),file=log)
        for k in hit[2]: key(k); time.sleep(7)
        if hit[0]=='chapters': stage=1; time.sleep(5 if W else 20)
        if hit[0]=='skip?': stage=2; print('%4.0f s  film skipped, the level comes'%t,file=log); break
        last=time.time(); time.sleep(2); continue
    if time.time()-last>(30 if stage==0 else 25):
        k='ret' if stage==0 else 'esc'; print('%4.0f s  nothing known for a while: %s'%(t,k),file=log); key(k); time.sleep(5); last=time.time()
    time.sleep(1)
print('%4.0f s  end, stage %d'%(time.time()-T0,stage),file=log)
for i in range(int(sys.argv[3]) if len(sys.argv)>3 and stage==2 else 40 if stage==2 else 0):
    time.sleep(20); shot().save(S+('w' if W else '')+'level%02d.png'%i)
