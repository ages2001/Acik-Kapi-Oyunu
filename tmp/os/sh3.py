# sh3.py OUT COLS FILE... : pictures with a thin line between them
import sys
from PIL import Image
c=int(sys.argv[2]); f=[Image.open(x).convert('RGB') for x in sys.argv[3:]]; w,h=640,480
o=Image.new('RGB',((w+4)*c-4,(h+4)*((len(f)+c-1)//c)-4),(40,40,40))
for i,a in enumerate(f): o.paste(a,((i%c)*(w+4),(i//c)*(h+4)))
o.save(sys.argv[1])
