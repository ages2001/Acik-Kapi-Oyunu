"""watch.py VMDIR PREFIX SECS [EVERY] : a picture whenever the guest's screen has changed noticeably; pictures PREFIX_hhmmss.png, log PREFIX.log"""
import subprocess,sys,time
from PIL import Image,ImageChops
vm,pre,secs=sys.argv[1],sys.argv[2],float(sys.argv[3]); ev=float(sys.argv[4]) if len(sys.argv)>4 else 20
last=None; t0=time.time(); log=open(pre+'.log','a',buffering=1)
while time.time()-t0<secs:
    f=pre+'_cur.png'; subprocess.run(['python3','/home/claude/sr/qmp.py',vm+'/q.sock','shot',f],capture_output=True)
    try: im=Image.open(f).convert('RGB'); im.load()
    except Exception: time.sleep(ev); continue
    d=1.0 if last is None or last.size!=im.size else sum(ImageChops.difference(im,last).convert('L').histogram()[24:])/float(im.width*im.height)
    if d>0.004:
        n='%s_%s.png'%(pre,time.strftime('%H%M%S')); im.save(n); last=im; print(time.strftime('%H:%M:%S'),'%.3f'%d,n,file=log)
    time.sleep(ev)
