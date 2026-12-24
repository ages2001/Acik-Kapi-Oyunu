#!/bin/bash
# k.sh DISPLAY KEY [SECONDS]: hold a key
export DISPLAY=$1; xdotool keydown $2; python3 -c "import time; time.sleep(${3:-0.2})"; xdotool keyup $2
