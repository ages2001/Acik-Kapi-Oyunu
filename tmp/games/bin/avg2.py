"""avg2.py IN.png OUT.png : the same screenshot with 2x2 points averaged - what the eye sees of a dot pattern"""
import sys
from PIL import Image
im=Image.open(sys.argv[1]).convert('RGB'); im.resize((im.width//2,im.height//2),Image.BOX).resize(im.size,Image.BILINEAR).save(sys.argv[2])
