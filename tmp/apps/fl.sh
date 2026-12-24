#!/bin/bash
# fl.sh FILE[=8.3NAME]... DEST : files to the running guest by floppy (DEST like D:\T or C:\REXAPPS\REX)
source /tmp/apps/env.sh
D="${@: -1}"; set -- "${@:1:$(($#-1))}"
F=$VM/flx$(( $(date +%s) % 2 )).img; export TZ=Europe/Istanbul
mformat -C -f 1440 -i $F ::
for a in "$@"; do s="${a%%=*}"; n="$(basename "$s" | tr a-z A-Z)"; [[ "$a" == *=* ]] && n="${a#*=}"; mcopy -o -i $F "$s" "::/$n" || exit 1; done
printf 'copy A:\\*.* %s\r\ndel %s\\GO.BAT\r\n' "$D" "$D" > /tmp/apps/GO.BAT; mcopy -o -i $F /tmp/apps/GO.BAT ::/GO.BAT
$V q hmp "change floppy0 $F raw" >/dev/null; $V task 'A:\GO.BAT'; $V settle 6 90 >/dev/null
