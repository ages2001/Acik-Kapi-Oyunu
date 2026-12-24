# up.sh FILE... : built files (bin/x86) into the running games VM's REX folder, by floppy
source /tmp/games/n/g.sh; f=""; for x in "$@"; do f="$f $REPO/bin/x86/$x"; done; $V fl /tmp/games/n/UP.BAT $f; $V run 'A:\UP.BAT'; sleep 12
