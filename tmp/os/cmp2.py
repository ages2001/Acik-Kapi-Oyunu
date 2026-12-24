# cmp2.py A.png B.png OUT [scale] [boxA] [boxB] : two pictures one above the other, enlarged
import sys
from PIL import Image
a=Image.open(sys.argv[1]).convert('RGB'); b=Image.open(sys.argv[2]).convert('RGB'); s=float(sys.argv[4]) if len(sys.argv)>4 else 2
def cr(im,i):
    return im.crop(tuple(int(x) for x in sys.argv[i].split(','))) if len(sys.argv)>i and sys.argv[i]!='-' else im
a=cr(a,5); b=cr(b,6)
f=lambda im: im.resize((int(im.width*s),int(im.height*s)),Image.NEAREST)
a=f(a); b=f(b)
if a.width+b.width+10<=1500: o=Image.new('RGB',(a.width+b.width+10,max(a.height,b.height)),(255,0,255)); o.paste(a,(0,0)); o.paste(b,(a.width+10,0))
else: o=Image.new('RGB',(max(a.width,b.width),a.height+b.height+10),(255,0,255)); o.paste(a,(0,0)); o.paste(b,(0,a.height+10))
o.save(sys.argv[3])
