"""csheet.py OUT.png TITLE COLS SPEC.txt : contact sheet with captions
SPEC lines:  file.png | program | right / wrong: text | [x y w h]   (state: + right, o works with faults, - does not work)"""
import sys, textwrap
from PIL import Image, ImageDraw, ImageFont
out, title, cols, spec = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4]
F = '/usr/share/fonts/truetype/dejavu/DejaVuSans'
b, r, t = ImageFont.truetype(F + '-Bold.ttf', 17), ImageFont.truetype(F + '.ttf', 14), ImageFont.truetype(F + '-Bold.ttf', 24)
rows = [[y.strip() for y in x.split('|')] for x in open(spec) if x.strip() and not x.startswith('#')]
CW, CH, CAP, G = 640, 480, 92, 14
n = (len(rows) + cols - 1) // cols
im = Image.new('RGB', (cols * (CW + G) + G, 60 + n * (CH + CAP + G) + G), (244, 244, 246)); d = ImageDraw.Draw(im)
d.text((G, 16), title, fill=(20, 20, 30), font=t)
col = {'+': (20, 120, 50), 'o': (170, 105, 0), '-': (175, 30, 30)}; word = {'+': 'right', 'o': 'runs, with faults', '-': 'does not work yet'}
for k, q in enumerate(rows):
    x, y = G + (k % cols) * (CW + G), 60 + (k // cols) * (CH + CAP + G)
    p = Image.open(q[0]).convert('RGB')
    if len(q) > 4 and q[4]: a = [int(v) for v in q[4].split()]; p = p.crop((a[0], a[1], a[0] + a[2], a[1] + a[3]))
    if p.size[0] > CW or p.size[1] > CH: p.thumbnail((CW, CH), Image.LANCZOS)
    im.paste(p, (x + (CW - p.size[0]) // 2, y)); d.rectangle((x - 1, y - 1, x + CW, y + CH), outline=(150, 150, 160))
    d.text((x, y + CH + 6), q[1], fill=(20, 20, 30), font=b); w = d.textlength(q[1], font=b)
    d.text((x + w + 12, y + CH + 8), word[q[2]], fill=col[q[2]], font=r)
    for i, l in enumerate(textwrap.wrap(q[3], 84)[:3]): d.text((x, y + CH + 30 + 18 * i), l, fill=(60, 60, 70), font=r)
im.save(out, optimize=True); print(out, im.size)
