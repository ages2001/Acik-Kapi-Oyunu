# ov.py OUT PREFIX COLS NAME... : an overview of pictures at their size
import sys
from PIL import Image
out,pre,c=sys.argv[1],sys.argv[2],int(sys.argv[3]); n=sys.argv[4:]
o=Image.new('RGB',(648*c,488*((len(n)+c-1)//c)),(255,0,255))
for i,x in enumerate(n):
    try: o.paste(Image.open(f'/tmp/os/{pre}-{x}.png').convert('RGB'),((i%c)*648,(i//c)*488))
    except Exception as e: print(x,e)
o.save(out)
