# source this: the Java VM.  SNDREC=1: record its sound to /tmp/java/snd.wav (delete it afterwards), else -audiodev none
. /home/claude/out/java/env.sh
[ -n "$SNDREC" ] || SND="-audiodev none,id=a -device AC97,audiodev=a"
V="python3 /tmp/games/n/vm.py"; N=/tmp/games/n
jboot() { MEM=${1:-1150} TBSIZE=256 EXTRA="$SND $NIC" $V boot net nologon | tail -1; python3 /tmp/java/logon2.py | tail -1; $V q key esc wait 4 | tail -1; }
# since 23.12. 16:45 WINVBE 1.3 is on the java VM too; with it no AC97 card (STOP 0A with AUDIONT.SYS)
jb8() { MEM=${1:-768} TBSIZE=256 EXTRA="$NIC" $V boot net nologon | tail -1; python3 $N/logon8.py; }
# HD Audio works beside WINVBE (AC97 and ich9-intel-hda do not: STOP 0A): jb8s MB = with sound recorded to /tmp/java/snd.wav (delete it afterwards)
jb8s() { rm -f /tmp/java/snd.wav; MEM=${1:-768} TBSIZE=256 EXTRA="$NIC -audiodev wav,id=a,path=/tmp/java/snd.wav,out.frequency=44100 -device intel-hda -device hda-duplex,audiodev=a" $V boot net nologon | tail -1; python3 $N/logon8.py; }
# QEMU: "sendkey X HOLD" occupies the queue for 2 x HOLD ms; the next keys wait behind it
# DDISK=e351.raw: the second disk image as D: (on the second controller NT 3.1 reads it only below 504 MB)
