#!/usr/bin/env python3
# sheet.py OUT PIC... : small pictures side by side, to look at many at once
import sys; from PIL import Image
P=[Image.open(p).convert('RGB').resize((426,320)) for p in sys.argv[2:]]; W=3; H=(len(P)+W-1)//W; S=Image.new('RGB',(W*430,H*324),'red')
for i,p in enumerate(P): S.paste(p,(i%W*430,i//W*324))
S.save(sys.argv[1])
