"""cmpd.py DIR_A DIR_B [DIR_REF] : the 24 test pictures: points that differ between A and B by more than 0 / 8 / 32 in a channel; with REF also each one's distance from it"""
import sys,glob,os
import numpy as np
from PIL import Image
a,b=sys.argv[1:3]; r=sys.argv[3] if len(sys.argv)>3 else None
def L(p): return np.asarray(Image.open(p).convert('RGB')).astype(int)
for p in sorted(glob.glob(a+'/SH*.BMP')):
    n=os.path.basename(p); q=b+'/'+n
    if not os.path.exists(q): print(n,'missing'); continue
    x,y=L(p),L(q); d=np.abs(x-y).max(2); t='%s  >0 %6d  >8 %6d  >32 %5d  most %3d'%(n,(d>0).sum(),(d>8).sum(),(d>32).sum(),d.max())
    if r and os.path.exists(r+'/'+n):
        w=L(r+'/'+n); e=np.abs(x-w).max(2); f=np.abs(y-w).max(2); t+='   | against the reference: A >8 %6d >32 %5d,  B >8 %6d >32 %5d'%((e>8).sum(),(e>32).sum(),(f>8).sum(),(f>32).sum())
    print(t)
