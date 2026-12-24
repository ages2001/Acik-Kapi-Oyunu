import numpy as np, sys
from PIL import Image
D='/tmp/games/ab/'; L=lambda n: np.asarray(Image.open(D+n+'.BMP').convert('RGB')).astype(int)
a,b,w=sys.argv[1:4]; o,n,w_=L(a),L(b),L(w)
print('brightest',o.max(),n.max(),w_.max(),' mean %.1f %.1f %.1f'%(o.mean(),n.mean(),w_.mean()))
def c(x,y,t): d=np.abs(x-y).max(2); print('%-14s of %d points: differ %d, by more than 8: %d, 32: %d, most %d, mean difference %.3f'%(t,d.size,(d>0).sum(),(d>8).sum(),(d>32).sum(),d.max(),d.mean())); return d
c(o,n,a+' - '+b); c(o,w_,a+' - '+w); d=c(n,w_,b+' - '+w)
Image.fromarray(np.clip(d*4,0,255).astype('uint8')).save(D+'dn.png')
S=(640,480); W=Image.new('RGB',(1280,960))
for i,k in enumerate((a,b,w)): W.paste(Image.open(D+k+'.BMP').convert('RGB').resize(S,Image.BOX if 0 else Image.LANCZOS),(640*(i%2),480*(i//2)))
W.paste(Image.open(D+'dn.png').convert('RGB').resize(S),(640,480)); W.save(D+'m.png')
