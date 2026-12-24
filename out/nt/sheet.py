"""sheet.py OUT.png COLS IMG... : screenshots side by side"""
import sys
from PIL import Image
o, c, l = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
ims = [Image.open(x).convert('RGB') for x in l]; w = max(i.size[0] for i in ims); h = max(i.size[1] for i in ims)
r = (len(ims) + c - 1) // c; m = Image.new('RGB', (w * c + 4 * (c - 1), h * r + 4 * (r - 1)), (40, 40, 40))
for k, i in enumerate(ims): m.paste(i, ((k % c) * (w + 4), (k // c) * (h + 4)))
m.save(o)
