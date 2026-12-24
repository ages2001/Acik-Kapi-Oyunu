set pagination off
set architecture i386
set confirm off
target remote /home/claude/vm/games/gdb.sock
set $c = 0
hbreak *0x6eb66f50
commands
silent
printf "register %08x ob %08x from %08x head %08x\n", *(unsigned*)($esp+4), *(unsigned*)($esp+8), *(unsigned*)$esp, *(unsigned*)0x6eb73084
set $c = $c + 1
if $c > 2
detach
quit
end
continue
end
watch *(unsigned*)0x6eb73084
commands
silent
printf "write: now %08x eip %08x\n", *(unsigned*)0x6eb73084, $eip
x/12xw $esp
continue
end
continue
