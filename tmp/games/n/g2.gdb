set pagination off
set architecture i386
set confirm off
target remote /home/claude/vm/games/gdb.sock
hbreak *0x3bf56c19
commands
silent
printf "load %s via %08x ecx %08x\n", (char*)*(unsigned*)$esp, *(unsigned*)($edx+$ebx+0x10), $ecx
continue
end
hbreak *0x3bf56c1d
commands
silent
printf "  -> %08x err %u\n", $eax, *(unsigned*)(*(unsigned*)0x7ffee018+0x34)
continue
end
continue
