"""walk.py SECS : press Return whenever the picture stands still, keep every different page as /tmp/os/wk-N.png, stop at the task bar"""
import subprocess,time,sys,os
from PIL import Image, ImageChops
import numpy as np
V=['python3','/home/claude/out/os/osvm.py']
def shot():
    subprocess.run(V+['shot','/tmp/os/wk.png'],capture_output=True)
    im=Image.open('/tmp/os/wk.png').convert('RGB'); im.load(); return im
def same(a,b,t=0.002): return a.size==b.size and (np.abs(np.asarray(a.convert('L'),int)-np.asarray(b.convert('L'),int))>30).mean()<t
def bar(im):
    a=np.asarray(im); h,w=a.shape[:2]; return w>=640 and (abs(a[h-12,w//2].astype(int)-192)<12).all() and (abs(a[h-12,w//3].astype(int)-192)<12).all()
t0=time.time(); last=shot(); n=0; pages=[]; still=0
while time.time()-t0<float(sys.argv[1]):
    time.sleep(3); im=shot()
    if im.size[0]==720 or im.size[1]==400:
        text=globals().get("text",0)+1 if same(im,last) else 0; last=im
        if text>30: print("a boot or text screen stands still"); break
        continue
    text=0
    if bar(im): print('task bar after %.0f s'%(time.time()-t0)); break
    if same(im,last): still+=1
    else: still=0
    last=im
    if still==2:
        if not any(same(im,p,0.004) for p in pages): pages.append(im); n+=1; im.save('/tmp/os/wk-%d.png'%n)
        subprocess.run(V+['q','key',os.environ.get('KEY','ret')],capture_output=True); still=0
print(n,'pages, %.0f s'%(time.time()-t0))
