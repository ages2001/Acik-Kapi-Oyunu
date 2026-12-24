#!/bin/bash
# close31.sh : Alt+F4 (and "no") for the front window, never for Program Manager (that logs off)
source /home/claude/out/os/env31.sh
$V shot /tmp/os/cl.png >/dev/null; python3 -c "
from PIL import Image
im=Image.open('/tmp/os/cl.png').convert('RGB'); p=[im.getpixel((x,246)) for x in (545,600)]
raise SystemExit(1 if im.size==(640,480) and all(r<40 and g<40 and b>120 for r,g,b in p) else 0)" && $V q key alt-f4 wait 2 key n wait 1 >/dev/null || echo "Program Manager is in front: left alone"
