#!/bin/bash
# x2film.sh rex|wine : title, then nothing pressed: the demo shows its trailer; pictures of it
/tmp/games/bin/wkill.sh
(T=${T:-200} EXE="explorer /desktop=x2,1024x768 XXL2DEMO.exe" /tmp/games/bin/x2w.sh $1 1 >/dev/null 2>&1 &)
/tmp/games/bin/wk.sh -:30 Return:0.2 -:6 Return:0.2 -:8 Return:0.2 -:45 shot:/tmp/games/w/f1.png -:7 shot:/tmp/games/w/f2.png -:7 shot:/tmp/games/w/f3.png -:7 shot:/tmp/games/w/f4.png -:7 shot:/tmp/games/w/f5.png -:7 shot:/tmp/games/w/f6.png
python3 -I - $1 <<'P'
from PIL import Image
import sys
w=Image.new('RGB',(1200,600))
for i in range(6): w.paste(Image.open('/tmp/games/w/f%d.png'%(i+1)).convert('RGB').crop((0,0,800,600)).resize((400,300)),(400*(i%3),300*(i//3)))
w.save('/tmp/games/t/f_%s.png'%sys.argv[1])
P
