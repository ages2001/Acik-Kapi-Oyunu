# inst.sh : D:\SETUP by its pages into D:\REXAPPS\REX, then restart without SETUP
export VM=/home/claude/vm/pk V=/home/claude/sr/vm.py REPO=/home/claude/RetroExtender; cd $VM
MEM=256 $V boot | tail -1; $V task 'D:\SETUP\REXSETUP.EXE' | tail -1; $V settle 5 90 | tail -1
$V q key alt-n wait 2 key alt-a wait 1 key alt-n wait 3 key alt-n wait 3 key ret wait 3 rclick 300 197 wait 1 key end key shift-home type 'D:\REXAPPS\REX' wait 2 key alt-n wait 3 key alt-i wait 1 key ret wait 4 >/dev/null
