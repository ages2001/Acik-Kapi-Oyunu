import sys
from PIL import Image
F = sys.argv[1:]; n = len(F); c = 3; W, H = 320, 240
s = Image.new('RGB', (W * min(c, n), H * ((n + c - 1) // c)))
for i, f in enumerate(F): s.paste(Image.open(f).convert('RGB').crop((192, 167, 832, 647)).resize((W, H), Image.BOX), (W * (i % c), H * (i // c)))
s.save('/tmp/games/s.png')
