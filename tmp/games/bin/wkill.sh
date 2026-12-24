#!/bin/bash
# ends what runs in my own Wine prefix (nothing else)
env -i HOME=/tmp/games/whome WINEPREFIX=/tmp/games/wpfx PATH=/usr/bin:/bin $(which wineserver || echo /usr/lib/wine/wineserver) -k; python3 -c "import time; time.sleep(1.5)"
