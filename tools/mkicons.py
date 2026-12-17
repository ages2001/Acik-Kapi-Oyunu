#!/usr/bin/env python3
# mkicons.py - generate RetroExtender icons
# by ages2001
#
# Produces:
#   res/REXAPP.ICO   application icon (CRT monitor + orange "uplift" chevron)
#   res/REXUNIN.ICO  uninstall icon (the app icon with a red X overlay)
#   res/*.png        preview renders
#
# Each ICO carries 48/32/16 px images; a 16-colour 32/16 px pair is added via
# icotool for the NT 3.x tier.  Run from the project root.

import os, subprocess
from PIL import Image, ImageDraw

OUT = os.path.join(os.path.dirname(__file__), "..", "res")
os.makedirs(OUT, exist_ok=True)

# palette
BODY   = (38, 50, 66)      # slate monitor body
BODY2  = (28, 38, 52)
SCREEN = (24, 160, 168)    # teal screen
SCREEN2= (16, 110, 120)
BEZEL  = (18, 24, 34)
ACCENT = (247, 148, 29)    # orange chevron
ACCENT2= (255, 196, 97)
STAND  = (52, 66, 86)
RED    = (214, 40, 40)

def rrect(d, box, r, fill):
    d.rounded_rectangle(box, radius=r, fill=fill)

def draw_app(sz):
    S = sz * 8                      # supersample
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    m = int(S * 0.07)
    # monitor body
    rrect(d, (m, m, S-m, int(S*0.80)), int(S*0.10), BODY)
    rrect(d, (m, m, S-m, int(S*0.80)), int(S*0.10), None)
    # screen
    sx0, sy0, sx1, sy1 = int(S*0.16), int(S*0.15), int(S*0.84), int(S*0.66)
    rrect(d, (sx0, sy0, sx1, sy1), int(S*0.045), BEZEL)
    rrect(d, (sx0+int(S*0.03), sy0+int(S*0.03), sx1-int(S*0.03), sy1-int(S*0.03)),
          int(S*0.03), SCREEN)
    # subtle scanline shading
    for yy in range(sy0+int(S*0.03), sy1-int(S*0.03), max(1,int(S*0.03))):
        d.line((sx0+int(S*0.03), yy, sx1-int(S*0.03), yy), fill=SCREEN2, width=1)
    # "uplift" double chevron (extend/upgrade)
    cx = S//2
    for i,(oy,col) in enumerate(((0.52,ACCENT),(0.40,ACCENT2))):
        yb = int(S*oy)
        w  = int(S*0.015)+ S//90
        d.line((int(S*0.34), yb, cx, int(S*(oy-0.12))), fill=col, width=int(S*0.05))
        d.line((cx, int(S*(oy-0.12)), int(S*0.66), yb), fill=col, width=int(S*0.05))
    # stand
    d.rectangle((int(S*0.44), int(S*0.80), int(S*0.56), int(S*0.86)), fill=STAND)
    rrect(d, (int(S*0.33), int(S*0.86), int(S*0.67), int(S*0.92)), int(S*0.02), STAND)
    return img.resize((sz, sz), Image.LANCZOS)

def add_red_x(img):
    sz = img.size[0]
    S = sz * 8
    big = img.resize((S, S), Image.LANCZOS).copy()
    d = ImageDraw.Draw(big)
    pad = int(S*0.14); w = int(S*0.11)
    # white outline then red stroke for contrast at small sizes
    for col,wd in (((255,255,255,255), w+int(S*0.05)), (RED+(255,), w)):
        d.line((pad, pad, S-pad, S-pad), fill=col, width=wd)
        d.line((S-pad, pad, pad, S-pad), fill=col, width=wd)
    return big.resize((sz, sz), Image.LANCZOS)

sizes = [48, 32, 24, 16]
app_imgs = {s: draw_app(s) for s in sizes}
uni_imgs = {s: add_red_x(app_imgs[s]) for s in sizes}

# save previews
app_imgs[48].save(os.path.join(OUT, "REXAPP.png"))
uni_imgs[48].save(os.path.join(OUT, "REXUNIN.png"))

# 32bpp multi-size ICO via PIL
app_imgs[48].save(os.path.join(OUT, "REXAPP.ICO"),
                  sizes=[(48,48),(32,32),(24,24),(16,16)])
uni_imgs[48].save(os.path.join(OUT, "REXUNIN.ICO"),
                  sizes=[(48,48),(32,32),(24,24),(16,16)])

# 16-colour companions for NT 3.x via icotool (if available)
def write_16c(imgs, base):
    pngs = []
    for s in (32, 16):
        p = os.path.join(OUT, f"_{base}{s}_16c.png")
        imgs[s].convert("RGB").quantize(colors=16).save(p)
        pngs.append(p)
    out = os.path.join(OUT, f"{base}16.ICO")
    try:
        subprocess.run(["icotool","-c","-o",out,*pngs], check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    except Exception as e:
        print("icotool 16c skip:", e)
    for p in pngs:
        try: os.remove(p)
        except OSError: pass

write_16c(app_imgs, "REXAPP")
write_16c(uni_imgs, "REXUNIN")
print("icons written to", os.path.normpath(OUT))
