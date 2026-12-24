"""cells.py N COLS ROWS [REF_DIR] : scene N of SHDTEST cell by cell: mine against Wine's; a sheet in t/m0.png"""
import sys,numpy as np
from PIL import Image
n,c,ro=[int(x) for x in sys.argv[1:4]]; ref=sys.argv[4] if len(sys.argv)>4 else 'wine'
a=Image.open('/tmp/games/shp/rex/SH%02d.BMP'%n).convert('RGB'); b=Image.open('/tmp/games/shp/%s/SH%02d.BMP'%(ref,n)).convert('RGB'); d=np.abs(np.asarray(a).astype(int)-np.asarray(b).astype(int)).max(2)
cx,cy=320//c,240//ro; bad=0
for i in range(c*ro):
    q=d[i//c*cy+2:i//c*cy+cy-2,i%c*cx+2:i%c*cx+cx-2]
    if (q>4).sum()>q.size*0.01: bad+=1; print('cell %2d: %4.1f %% of the points off by more than 4, most %d, mean %.2f'%(i,100.0*(q>4).sum()/q.size,q.max(),q.mean()))
print('scene %d: %d of %d cells differ'%(n,bad,c*ro))
W=Image.new('RGB',(1290,320)); W.paste(a.resize((430,320),Image.NEAREST),(0,0)); W.paste(b.resize((430,320),Image.NEAREST),(430,0)); W.paste(Image.fromarray(np.clip(d*3,0,255).astype('uint8')).convert('RGB').resize((430,320),Image.NEAREST),(860,0)); W.save('/tmp/games/t/m0.png')
