# safe.py IN OUT : blackens the key field when the picture shows Setup's product key page (so it is never looked at or kept)
import sys
from PIL import Image, ImageDraw, ImageChops
ref = Image.open('/home/claude/out/office/01-o12-setup-product-key-page.png').convert('L').crop((85, 48, 275, 76))
im = Image.open(sys.argv[1]).convert('RGB'); im.load()
if im.size == (640, 480):
    d = ImageChops.difference(im.convert('L').crop((85, 48, 275, 76)), ref).point(lambda v: 255 if v > 60 else 0).histogram()[255]
    if d < 200: ImageDraw.Draw(im).rectangle((84, 220, 378, 243), fill=(0, 0, 0)); print('key page - field masked')
im.save(sys.argv[2])
