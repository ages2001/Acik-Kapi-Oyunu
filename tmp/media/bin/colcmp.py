#!/usr/bin/env python3
"""colcmp.py FILM PICTURE X0 Y0 X1 Y1 T0 T1 : colours of a screenshot's part against the film, by means over 8x8 points (16-colour screens mix them)"""
from PIL import Image
import numpy as np, subprocess, sys
film=sys.argv[1]; f=sys.argv[2]; box=tuple(int(x) for x in sys.argv[3:7]); t0,t1=float(sys.argv[7]),float(sys.argv[8])
def fr(t,w,h):
    r=subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-ss','%.3f'%t,'-i',film,'-frames:v','1','-vf','scale=%d:%d'%(w,h),'-f','rawvideo','-pix_fmt','rgb24','-'],capture_output=True).stdout
    return np.frombuffer(r,np.uint8).reshape(h,w,3).astype(float)
def blk(a,n=8):
    h,w=a.shape[0]//n*n,a.shape[1]//n*n; return a[:h,:w].reshape(h//n,n,w//n,n,3).mean((1,3))
a=np.asarray(Image.open(f).convert('RGB').crop(box)).astype(float); h,w=a.shape[:2]; A=blk(a); best=None; t=t0
while t<=t1:
    B=blk(fr(t,w,h)); c=[np.corrcoef(A[...,k].ravel(),B[...,k].ravel())[0,1] for k in range(3)]; s=sum(c)
    if best is None or s>best[0]: best=(s,t,np.abs(A-B).mean((0,1)),c,A.mean((0,1)),B.mean((0,1)))
    t+=0.2
s,t,e,c,m,n=best; print(f.split('/')[-1],'film at %.1f s: difference R G B'%t,e.round(1),'correlation',np.round(c,3),'mean shown',m.round(0),'film',n.round(0))
