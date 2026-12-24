set pagination off
set architecture i386
set confirm off
target remote /home/claude/vm/games/gdb.sock
hbreak *0x4018f0 if *(unsigned*)0x4018f0 == 0x041cec81
commands
silent
printf "esp %08x slot %08x holds %08x; teb-limits %08x %08x\n", $esp, $esp-0x41c+0x10, *(unsigned*)($esp-0x41c+0x10), 0, 0
x/24xw $esp-0x41c
detach
quit
end
continue
