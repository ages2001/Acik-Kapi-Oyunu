#!/bin/bash
# wshot.sh [FILE]: the whole Wine display, at 60 %
DISPLAY=:81 import -window root /tmp/games/w/ws.png; python3 - "$@" <<'P'
import sys
from PIL import Image
im=Image.open('/tmp/games/w/ws.png').convert('RGB'); im.resize((im.width*6//10, im.height*6//10), Image.LANCZOS).save(sys.argv[1] if len(sys.argv)>1 else '/tmp/games/s.png')
P
