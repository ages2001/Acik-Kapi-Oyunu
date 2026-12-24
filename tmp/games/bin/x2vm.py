#!/usr/bin/env python3
"""x2vm.py : the XXL 2 demo on NT 3.1 by itself: menus as far as the level (by reference pictures), then through the opening scene to the game, keys, pause menu, a clean end; log /tmp/games/t/x2vm.log, pictures shots/v_*.png"""
import subprocess,time,re,sys
from PIL import Image
import numpy as np
V=['python3','/tmp/games/bin/vm.py']; S='/tmp/games/shots/'; log=open('/tmp/games/t/x2vm.log','w',buffering=1); T0=time.time()
def say(t): print('%s %5.0f s  %s'%(time.strftime('%H:%M:%S'),time.time()-T0,t),file=log)
def trace():
    subprocess.run(V+['get','D:\\XXL2\\X.TXT','/tmp/games/t/xv.txt'],capture_output=True)
    try: t=open('/tmp/games/t/xv.txt',errors='replace').read()
    except OSError: return 0,0,''
    if t.count('process start D:\\XXL2\\GAMEMO')<=OLD: return 0,0,''
    i=t.rfind('process start D:\\XXL2\\GAMEMO'); L=re.findall(r'REXDX (\d+) frames in (\d+) ms; per frame: .*?(\d+) primitives',t[max(i,0):]) if i>=0 else []
    return sum(int(a) for a,_,_ in L), int(L[-1][2]) if L else 0, '%s in %s ms'%(L[-1][0],L[-1][1]) if L else ''
def shot(name=None):
    p=S+name if name else '/tmp/games/t/xw.png'; subprocess.run(V+['shot',p],capture_output=True); return Image.open(p).convert('RGB')
def key(k,h=1200): subprocess.run(V+['q','hmp','sendkey %s %d'%(k,h)],capture_output=True)
def bright(im): return np.asarray(im).mean()
OLD=int(sys.argv[3]) if len(sys.argv)>3 else 0     # runs that are in the trace already
# 1: to the level.  Enter at each page, until the pictures have many triangles
last=0; n0=0; chap=0
while time.time()-T0<900:
    n,p,l=trace()
    if p>5000: say('the level is drawn: %d pictures so far, %d triangles, %s'%(n,p,l)); break
    im=shot()
    if (np.asarray(im)[:90].mean()<4 and np.asarray(im)[240:].mean()<1.5 and chap): time.sleep(3); continue       # the level loads: no keys
    if np.asarray(im)[20:60,320:500].mean()>60 and np.asarray(im)[240:].mean()<3: chap=1; say('the chapters')
    if n and time.time()-last>25 and bright(im)<60: say('page (brightness %.0f), %d pictures: Enter'%(bright(im),n)); im.save(S+'v_page%02d.png'%n0); n0+=1; key('ret'); last=time.time()
    time.sleep(3)
# 2: the opening scene, a picture every so often
n1,_,_=trace(); k=0; end=int(sys.argv[1]) if len(sys.argv)>1 else 230; seen=n1
while time.time()-T0<float(sys.argv[2]) if len(sys.argv)>2 else 5400:
    n,p,l=trace()
    if n>=seen+8: seen=n; im=shot('v_open%03d.png'%(n-n1)); say('picture %d of the level (%s, %d triangles), brightness %.0f'%(n-n1,l,p,bright(im)))
    if n-n1>=end: break
    time.sleep(5)
say('end of part 2')
