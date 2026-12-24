import sys
from PIL import Image
f=sys.argv[2:]; c=4; w=Image.new('RGB',(400*c,300*((len(f)+c-1)//c)))
for i,p in enumerate(f): w.paste(Image.open(p).convert('RGB').crop((0,0,800,600)).resize((400,300)),(400*(i%c),300*(i//c)))
w.save(sys.argv[1])
