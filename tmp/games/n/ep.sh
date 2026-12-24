#!/bin/bash
# ep.sh OVERRIDES SECONDS PROG : ePSXe under Wine with some of REX's DLLs, picture wg.png
cd /tmp/games/g/epsxe; rm -f /tmp/games/n/wg.txt; export WOVR="$1;winedbg.exe=d" WENV="REX_TRACE=Z:\\tmp\\games\\n\\wg.txt $XENV"
WOVR=winedbg.exe=d /tmp/games/bin/wine.sh reg delete "HKCU\\Software\\epsxe" /f >/dev/null 2>&1; rm -rf memcards
(setsid timeout $(($2+3)) nice -n 5 /tmp/games/bin/wine.sh ./ePSXe.exe -hle -nogui "Z:\\tmp\\games\\g\\epsxe\\isos\\$3" > /tmp/games/n/wg.log 2>&1 &)
python3 -c "import time; time.sleep($2)"; DISPLAY=:81 import -window root /tmp/games/n/wg.png; python3 -I -c "
from PIL import Image
c=Image.open('/tmp/games/n/wg.png').convert('RGB').getcolors(1000000); print(len(c),'colours', sorted(c)[-3:])"; grep -a "Frames\|wine\|Unh" /tmp/games/n/wg.log | tail -2; sleep 4
