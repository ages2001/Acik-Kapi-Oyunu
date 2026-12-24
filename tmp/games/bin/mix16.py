#!/usr/bin/env python3
"""mix16.py IN.png OUT.png EXP : what dxscreen.c makes of a picture on NT 3.1's 16 colours, with another curve"""
import sys, math
import numpy as np
from PIL import Image
E=float(sys.argv[3])
rep=[0,0x800000,0x008000,0x808000,0x000080,0x800080,0x008080,0x808080,0xC0C0C0,0xFF0000,0x00FF00,0xFFFF00,0x0000FF,0xFF00FF,0x00FFFF,0xFFFFFF]
n31=[0,0xA80057,0x00A857,0xA8A857,0x0000A8,0xA857A8,0x57A8A8,0x87888F,0xC0C7C8]
pal=[n31[i] if i<9 else rep[i] for i in range(16)]
P=np.array([[(c>>16)&255,(c>>8)&255,c&255] for c in pal]); R=[[(c>>16)&255,(c>>8)&255,c&255] for c in rep]
K=float(sys.argv[4]) if len(sys.argv)>4 else 0
curve=lambda v: 0 if v<=0 else int(round(4080.0*((v/255.0)**E if v>=K else (K/255.0)**E*v/K)))
q=np.array([[curve(int(x)) for x in p] for p in P]); at=[0]+[i*16+8 for i in range(1,15)]+[255]; lv=[curve(x) for x in at]
lum=q@np.array([77,150,29]); bay=[0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5]; W=np.array([3,4,2]); cells={tuple(x>>4 for x in r):i for i,r in reversed(list(enumerate(R)))}
pat=np.zeros((4096,16),np.uint8)
for c in range(4096):
    r,g,b=c>>8,(c>>4)&15,c&15
    if (r,g,b) in cells: pat[c]=cells[(r,g,b)]; continue
    t=np.array([lv[r],lv[g],lv[b]]); e=np.zeros(3,int); a=np.array([at[r],at[g],at[b]]); pen=(((a-P)**2)@W)*77; cd=[]
    for n in range(16):
        dd=((t+e-q)**2)@W+pen; k=int(np.argmin(dd)); cd.append(k); e=e+t-q[k]
    cd.sort(key=lambda k: lum[k])
    for i in range(16): pat[c][i]=cd[bay[i]]
im=np.array(Image.open(sys.argv[1]).convert('RGB')); h,w,_=im.shape
ix=((im[:,:,0]>>4).astype(int)<<8)|((im[:,:,1]>>4).astype(int)<<4)|(im[:,:,2]>>4); y,x=np.mgrid[0:h,0:w]
o=P[pat[ix,(y&3)*4+(x&3)]].astype(np.uint8); Image.fromarray(o).save(sys.argv[2])
print('EXP %.1f: mean of the numbers %s -> %s; of the light %s -> %s'%(E,im.reshape(-1,3).mean(0).round(1),o.reshape(-1,3).mean(0).round(1),(((im/255.)**2.2).reshape(-1,3).mean(0)*255).round(1),(((o/255.)**2.2).reshape(-1,3).mean(0)*255).round(1)))
