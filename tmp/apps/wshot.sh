#!/bin/bash
# wshot.sh OUT [WAIT] : picture of my Wine display
python3 -c "import time; time.sleep(${2:-1})"
DISPLAY=:91 import -window root "$1"
