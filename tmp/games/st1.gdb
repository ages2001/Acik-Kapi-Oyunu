set pagination off
set confirm off
set architecture i386
target remote /home/claude/vm/games/gdb.sock
hbreak *0x80116c6f if ($edx < 0x80000000)
continue
info registers
x/16xw $ebp-0x40
x/8i $eip-14
x/24xw $esp
detach
