"""x2enter.py rex|wine [SECS] : XXL 2 under Wine to the chapters, then Enter every 0.7 s while the level loads: does the game live on?"""
import subprocess,time,sys,os,re
import numpy as np
from PIL import Image
K=sys.argv[1]; S=float(sys.argv[2]) if len(sys.argv)>2 else 60
subprocess.run(['/tmp/games/bin/wkill.sh'],capture_output=True)
e=dict(os.environ,T='260',EXE='explorer /desktop=x2,1024x768 XXL2DEMO.exe',XENV=os.environ.get('XENV',''))
subprocess.Popen(['setsid','/tmp/games/bin/x2w.sh',K,'1'],env=e,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
D={'DISPLAY':':81','PATH':'/usr/bin:/bin'}
def alive(): return subprocess.run(['pgrep','-f','Gamemodule.elb|GameModule.elb'],capture_output=True).returncode==0
def shot(): subprocess.run(['import','-window','root','/tmp/games/w/en.png'],env=D); return Image.open('/tmp/games/w/en.png').convert('RGB').crop((0,0,800,600)).resize((640,480),Image.BOX)
def key(k,h=0.12): subprocess.run(['xdotool','keydown',k],env=D); time.sleep(h); subprocess.run(['xdotool','keyup',k],env=D)
ref=Image.open('/tmp/games/w/m2.png').convert('RGB'); ref=ref.crop((0,0,800,600)).resize((640,480),Image.BOX) if ref.size==(1024,768) else ref.resize((640,480)); b=(40,90,600,330); f=lambda im: np.asarray(im.crop(b).resize((70,30),Image.BOX)).astype(float)
time.sleep(12); t0=time.time(); last=0
while time.time()-t0<170:
    im=shot(); d=abs(f(im)-f(ref)).mean()
    if d<16: print('chapters after %.0f s'%(time.time()-t0)); break
    if time.time()-last>6: key('Return'); last=time.time()
    time.sleep(1)
else: print('chapters not seen'); sys.exit(1)
key('Return'); t1=time.time(); n=0; died=None
while time.time()-t1<S:
    key('Return',0.1); n+=1; time.sleep(0.6)
    if not alive(): died=time.time()-t1; break
print('%s: Enter %d times in %.0f s: %s'%(K,n,time.time()-t1,'the game ENDED after %.1f s'%died if died else 'the game lives')); shot().save('/tmp/games/t/en_%s.png'%K)
