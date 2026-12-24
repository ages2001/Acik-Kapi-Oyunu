import sys
from PIL import Image
fs=sys.argv[2:]; o=Image.new('RGB',(1200,300*((len(fs)+2)//3)))
for i,f in enumerate(fs): o.paste(Image.open(f).convert('RGB').crop((0,0,800,600)).resize((400,300)),(400*(i%3),300*(i//3)))
o.save(sys.argv[1])
