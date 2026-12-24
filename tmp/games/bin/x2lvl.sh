#!/bin/bash
# x2lvl.sh rex|wine SECS : the XXL 2 demo under Wine, by keys as far as chapter 1; stays running for T seconds
/tmp/games/bin/wkill.sh
(T=${T:-300} EXE="explorer /desktop=x2,1024x768 XXL2DEMO.exe" /tmp/games/bin/x2w.sh $1 1 >/dev/null 2>&1 &)
/tmp/games/bin/wk.sh -:26 Return:0.2 -:4 Return:0.2 -:6 Return:0.2 -:13 Return:0.2 -:4 shot:/tmp/games/w/m1.png Return:0.2 -:4 shot:/tmp/games/w/m2.png Return:0.2 -:22 Escape:0.2 -:3 Up:0.2 -:1 shot:/tmp/games/w/m3.png Return:0.2 -:$2 shot:/tmp/games/w/m4.png
python3 -I - <<'P'
from PIL import Image
w=Image.new('RGB',(1600,300))
for i in range(4): w.paste(Image.open('/tmp/games/w/m%d.png'%(i+1)).convert('RGB').crop((0,0,800,600)).resize((400,300)),(400*i,0))
w.save('/tmp/games/t/m.png')
P
