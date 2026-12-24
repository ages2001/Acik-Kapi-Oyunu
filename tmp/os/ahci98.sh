export EXTRA="-device ich9-ahci,id=ahci -drive id=sm,if=none,file=/home/claude/vm/os98/ahci.img,format=raw,cache=unsafe -device ide-hd,drive=sm,bus=ahci.0,serial=AHCIDISK01,model=REXSATA"
