"""go2.py NAME MAX [COMMAND...] : start COMMAND through C:\\T.BAT (REXLDR with trace), wait for a window that is not REXLDR's progress window and stands still
   env SAME = pictures in a row without a change (6 s apart, default 3); the pictures: /tmp/os/NAME.png, NAME-1.png ..."""
import sys,time,subprocess,os
import numpy as np
from PIL import Image
n,m=sys.argv[1],int(sys.argv[2]); cmd=' '.join(sys.argv[3:]); same_n=int(os.environ.get('SAME','3'))
SC=os.environ.get('VMPY','/home/claude/out/os/osvm.py'); D=os.environ.get('GD','/tmp/os'); V=['python3',SC]
RUN=os.environ.get('RUNP','C:\\T.BAT ')
def shot(f):
    subprocess.run(V+['shot',f],capture_output=True)
    try: im=Image.open(f).convert('RGB'); im.load(); return im
    except Exception: return None
def A(im): return np.asarray(im.convert('L'),dtype=np.int16)
def diff(a,b):
    if a.size!=b.size: return 1.0
    x,y=A(a)[:-28],A(b)[:-28]; return float((abs(x-y)>24).mean())
T=[np.asarray(Image.open('/tmp/os/ttl_active.png').convert('RGB')).min(axis=2)>200, None]
def prep(im):
    a=np.asarray(im); h,w=T[0].shape; g=(a[:,:,0]>185)&(a[:,:,1]>185)&(a[:,:,2]>185)
    H,W=g.shape
    for y in range(H//2-120,H//2+20):
        for x in range(W//2-200,W//2-60):
            if (g[y:y+h,x:x+w]==T[0]).all(): return True
    return False
b0=shot('%s/%s-0.png'%(D,n))
if cmd: subprocess.run(V+['run',RUN+cmd],capture_output=True)
t0=time.time(); last=None; same=0; seen=[]; idle=0
while time.time()-t0<m:
    time.sleep(5); im=shot('%s/%s.png'%(D,n))
    if im is None: print('no picture'); break
    if im.size[0]==720: print('TEXT MODE'); break
    d=diff(im,b0); p=prep(im) if im.size==b0.size else False
    if p: same=0; last=im; continue
    if last is not None and diff(im,last)<0.0008 and d>0.004: same+=1
    else: same=0
    if d>0.004 and (not seen or diff(im,seen[-1])>0.01): seen.append(im); im.save('%s/%s-%d.png'%(D,n,len(seen)))
    last=im; idle=idle+1 if d<=0.004 else 0
    if same>=same_n: break
    if idle>=int(os.environ.get('IDLE','16')): print('nothing but the desktop for %d s'%(idle*5)); break
print('%s: %.0f s, %d pictures, differs %.3f from before'%(n,time.time()-t0,len(seen),diff(last,b0) if last else -1))
