#!/bin/bash
# go.sh NAME MAXSECONDS COMMAND... - start through T.BAT, wait until a window other than REXLDR's stands still for ~20 s; pictures NAME.png
source /home/claude/out/os/env.sh; N=$1; M=$2; shift 2
$V shot /tmp/os/$N-0.png > /dev/null 2>&1
[ -n "$1" ] && $V run "C:\\T.BAT $*" > /dev/null 2>&1
python3 - "$N" "$M" <<'P'
import sys,time,subprocess,os
from PIL import Image, ImageChops
n,m=sys.argv[1],int(sys.argv[2]); V=['python3','/home/claude/out/os/osvm.py']
def shot(f):
    subprocess.run(V+['shot',f],capture_output=True)
    try: im=Image.open(f).convert('RGB'); im.load(); return im
    except Exception: return None
def diff(a,b):
    if a.size!=b.size: return 1.0
    a=a.crop((0,0,a.size[0],a.size[1]-28)); b=b.crop((0,0,b.size[0],b.size[1]-28))
    d=ImageChops.difference(a,b).convert('L').point(lambda x:255 if x>24 else 0); return d.histogram()[255]/float(a.size[0]*a.size[1])
T=[Image.open('/tmp/os/ttl_%s.png'%k).convert('RGB') for k in ('active','inactive')]
def bits(im,c): return bytes(1 if p==c else 0 for p in im.get_flattened_data())
TB=[bits(T[0],(255,255,255)),bits(T[1],max(T[1].getcolors(),key=lambda x:x[0] if x[1]!=(128,128,128) and x[1]!=(135,136,143) else -1)[1])]
def prep(im):                       # REXLDR's progress window: "RetroExtender" in the title bar, near the middle
    if im.size!=(640,480): return False
    w,h=T[0].size
    for x in (186,191,185,187,190,192):
        for y in (180,181,182):
            r=im.crop((x,y,x+w,y+h))
            for c in ((255,255,255),(195,199,203),(192,192,192),(192,196,200),(198,195,198)):
                b=bits(r,c)
                if b in TB: return True
    return False
base=Image.open('/tmp/os/%s-0.png'%n).convert('RGB'); t0=time.time(); last=None; same=0; k=0; idle=0; seen=[]
def ops():
    r=subprocess.run(['python3','/tmp/os/iost.py','1'],capture_output=True,text=True).stdout
    try: return int(r.split(' reads')[0].split()[-1])+int(r.split(' writes')[0].split()[-1])
    except Exception: return -1
while time.time()-t0<m:
    time.sleep(6); f='/tmp/os/%s.png'%n; im=shot(f)
    if im is None: print('no picture'); break
    if im.size[0]==720: print('TEXT MODE'); break
    d=diff(im,base); p=prep(im)
    if last is not None and diff(im,last)<0.0008 and d>0.004 and not p: same+=1
    else: same=0
    if d>0.004 and not p and (not seen or diff(im,seen[-1])>0.01): seen.append(im); im.save('/tmp/os/%s-%d.png'%(n,len(seen)))
    idle=idle+1 if d<=0.004 and ops()==0 else 0
    if idle>=6: print('nothing but the desktop, the disk is idle'); break
    last=im
    if same>=3: break
print('kept %d pictures;'%len(seen),'%s: %.0f s, differs %.3f from before, prep window %s'%(n,time.time()-t0,diff(last,base) if last else -1,prep(last) if last else None))
P
