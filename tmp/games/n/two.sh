# two.sh OUT X0 Y0 X1 Y1 FILES... : crops side by side
python3 - "$@" <<'P'
import sys
from PIL import Image
o,x0,y0,x1,y1=sys.argv[1],*map(int,sys.argv[2:6]); f=sys.argv[6:]; w,h=x1-x0,y1-y0; c=min(2,len(f))
m=Image.new('RGB',(w*c,h*((len(f)+c-1)//c)))
for i,p in enumerate(f): m.paste(Image.open(p).convert('RGB').crop((x0,y0,x1,y1)),(w*(i%c),h*(i//c)))
m.save(o)
P
