import sys
from PIL import Image
f=sys.argv[2:]; ims=[Image.open(x).convert('RGB') for x in f]
import math
n=len(ims); c=2 if n>1 else 1
if n>4: c=3
w=max(i.size[0] for i in ims); h=max(i.size[1] for i in ims); r=math.ceil(n/c)
o=Image.new('RGB',(w*c+4*(c-1),h*r+4*(r-1)),(255,0,255))
for k,i in enumerate(ims): o.paste(i,((k%c)*(w+4),(k//c)*(h+4)))
o.save(sys.argv[1])
