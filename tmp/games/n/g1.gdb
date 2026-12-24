set pagination off
set architecture i386
set confirm off
target remote /home/claude/vm/games/gdb.sock
hbreak *0x3bf56d03
commands
silent
printf "v %08x rel %08x cs %x\n", *(unsigned*)$edx, *(unsigned*)$eax, $cs
continue
end
hbreak *0x3bf56d1c
commands
silent
printf "DLL not loaded: ecx %08x\n", *(unsigned*)$esp
continue
end
hbreak *0x3bf56db1
commands
silent
printf "end %08x\n", *(unsigned*)0x3bf6e040
continue
end
continue
