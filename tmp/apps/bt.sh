#!/bin/bash
# bt.sh [boot args] : start my VM with an AC'97 card whose output is recorded in /tmp/apps/x/snd.wav
source /tmp/apps/env.sh; rm -f /tmp/apps/x/snd.wav
EXTRA="-audiodev wav,id=a0,path=/tmp/apps/x/snd.wav,out.frequency=44100 -device AC97,audiodev=a0 $XTRA" $V boot gdb "$@" 2>&1 | tail -1
