set pagination off
set architecture i386
set confirm off
target remote /home/claude/vm/games/gdb.sock
hbreak *0x7789514e if $edx == 0
commands
silent
printf "eip %08x eax %08x ebx %08x ecx %08x edx %08x esi %08x edi %08x ebp %08x esp %08x\n", $eip, $eax, $ebx, $ecx, $edx, $esi, $edi, $ebp, $esp
x/2i $eip
x/160xw $esp
detach
quit
end
continue
