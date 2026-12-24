set pagination off
set architecture i386
set confirm off
target remote /home/claude/vm/games/gdb.sock
hbreak *0x40819e
commands
silent
printf "CreateProcessA app %08x cmd [%s]\n", *(unsigned*)$esp, (char*)*(unsigned*)($esp+4)
detach
quit
end
continue
