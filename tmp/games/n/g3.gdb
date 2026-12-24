set pagination off
set architecture i386
set confirm off
target remote /home/claude/vm/games/gdb.sock
hbreak *0x3bf56c19
commands
silent
printf "load %s\n", (char*)*(unsigned*)$esp
continue
end
hbreak *0x778809e0
commands
silent
printf "    native LoadLibraryExA %s flags %x -> %08x\n", (char*)*(unsigned*)($esp+4), *(unsigned*)($esp+12), $eax
continue
end
hbreak *0x3bf56c1d
commands
silent
printf "  -> %08x\n", $eax
continue
end
continue
