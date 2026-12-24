# strip.py FILE... : pictures side by side (two in a row) into /tmp/games/s.png
import sys
from PIL import Image
f=sys.argv[1:]; o=Image.new('RGB',(1280,480*((len(f)+1)//2)))
for i,p in enumerate(f): o.paste(Image.open(p),((i%2)*640,(i//2)*480))
o.save('/tmp/games/s.png')
