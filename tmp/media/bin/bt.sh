#!/bin/bash
# bt.sh [boot options] : boot my VM with a clock tied to its instructions and the recording sound card
source /home/claude/out/media/env.sh; cd $VM; export REFDIR=/tmp/media/ref ICOUNT=${ICOUNT-shift=2,sleep=on} EXTRA="${EXTRA--audiodev wav,id=a,path=/tmp/media/snd.wav,out.frequency=44100 -device AC97,audiodev=a}"
python3 /tmp/media/bin/vm.py boot "$@" | tail -2
