export VM=/home/claude/vm/java REPO=/home/claude/wt/games OUTDIR=/home/claude/out/java WATCOM=/opt/watcom PATH=/opt/watcom/binl64:$PATH
V="python3 /home/claude/sr/vm.py"
# network ("boot ... net" with EXTRA="$NIC"): the guest's only way out is the host's HTTPS proxy at 10.0.2.100:3128
NIC="-nic user,model=rtl8139,restrict=on,guestfwd=tcp:10.0.2.100:3128-cmd:/home/claude/out/java/relay.sh"
# sound ("boot ..." with EXTRA="$SND" or "$NIC $SND"): AUDIONT on an AC97 card, what is played lands in /tmp/java/snd.wav
SND="-audiodev wav,id=a,path=/tmp/java/snd.wav,out.frequency=44100 -device AC97,audiodev=a"
