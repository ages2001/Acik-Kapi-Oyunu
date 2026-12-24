#!/bin/bash
# wpx.sh X Y RRGGBB [MAX] : wait until the pixel has the colour, then until the screen rests 3 s
source /tmp/apps/env.sh
for i in $(seq 1 ${4:-120}); do $V shot /tmp/apps/wp.png >/dev/null; c=$(python3 -c "
from PIL import Image
print('%02x%02x%02x'%Image.open('/tmp/apps/wp.png').convert('RGB').getpixel(($1,$2)))"); [ "$c" = "$3" ] && { $V settle 3 60 >/dev/null; exit 0; }; python3 -c "import time; time.sleep(1.5)"; done; echo "pixel $1,$2 is $c, not $3"; exit 1
