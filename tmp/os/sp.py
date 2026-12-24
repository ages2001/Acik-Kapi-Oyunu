# sp.py OUT PIC... : pictures side by side
import sys
from PIL import Image
f=[Image.open(x).convert('RGB') for x in sys.argv[2:]]; c=2 if len(f)>1 else 1
if len(f)>4: c=3
o=Image.new('RGB',(648*c,488*((len(f)+c-1)//c)),(255,0,255))
for i,a in enumerate(f): o.paste(a,((i%c)*648,(i//c)*488))
o.save(sys.argv[1])
