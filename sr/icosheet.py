"""icosheet.py OUT.png ICO... : the 16 colour .ICO files of rexicon.h, enlarged"""
import sys,os
from PIL import Image
fs=sys.argv[2:]; o=Image.new('RGB',(6*140,((len(fs)+5)//6)*140),(255,255,255))
for k,f in enumerate(fs):
    if not os.path.exists(f): continue
    b=open(f,'rb').read(); pal=[(b[62+4*i+2],b[62+4*i+1],b[62+4*i]) for i in range(16)]
    im=Image.new('RGB',(32,32),(255,255,255))
    for y in range(32):
        for x in range(32):
            if b[126+512+4*y+(x>>3)]>>(7-(x&7))&1: continue
            c=b[126+16*y+(x>>1)]; im.putpixel((x,31-y),pal[c&15 if x&1 else c>>4])
    o.paste(im.resize((128,128),0),(k%6*140+4,k//6*140+4))
o.save(sys.argv[1])
