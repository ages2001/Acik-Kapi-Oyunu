import sys
from PIL import Image
pre=sys.argv[1]; f=sys.argv[3:]; o=Image.new('RGB',(1290,484*((len(f)+1)//2)))
for i,n in enumerate(f): o.paste(Image.open(f'/tmp/os/{pre}-{n}.png').convert('RGB').resize((640,480)),((i%2)*645,(i//2)*484))
o.save(sys.argv[2])
