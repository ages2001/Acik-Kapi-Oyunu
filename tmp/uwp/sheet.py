# sheet.py OUT A B C D: up to 4 pictures (names in /tmp/uwp without .png) on one sheet, half size
import sys
from PIL import Image
n=sys.argv[2:]; W=Image.new('RGB',(1600,1200) if len(n)>2 else (1600,600))
for i,x in enumerate(n): W.paste(Image.open('/tmp/uwp/%s.png'%x).convert('RGB'),((i%2)*800,(i//2)*600))
W.save('/tmp/uwp/%s.png'%sys.argv[1])
