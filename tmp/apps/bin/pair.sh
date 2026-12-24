#!/bin/bash
# pair.sh "words1" S1 "words2" S2 : two steps, both pictures side by side in /tmp/apps/c3.png
cd /tmp/apps; bin/two.sh "$1" $2 >/dev/null; cp c1.png c2.png; bin/two.sh "$3" $4 >/dev/null
python3 -c "
from PIL import Image
a=Image.open('c2.png').convert('RGB');b=Image.open('c1.png').convert('RGB');c=Image.new('RGB',(1280,480));c.paste(a,(0,0));c.paste(b,(640,0));c.save('c3.png')"
