# source this: my own copy of vm.py (no -icount as in the common one; OVL, LOADVM for overlays) and the sound card
source /home/claude/out/games/env.sh
V="python3 /tmp/games/bin/vm.py"
unset ICOUNT; export EXTRA="-audiodev wav,id=a,path=/tmp/games/snd.wav,out.frequency=44100 -device AC97,audiodev=a"
