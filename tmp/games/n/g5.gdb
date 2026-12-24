set pagination off
set architecture i386
set confirm off
target remote /home/claude/vm/games/gdb.sock
hbreak *0x6eb671e0
commands
silent
printf "deregister %08x from %08x; unseen %08x seen %08x\n", *(unsigned*)($esp+4), *(unsigned*)$esp, *(unsigned*)0x6eb73084, *(unsigned*)0x6eb73080
set $o = *(unsigned*)0x6eb73084
set $k = 0
while $o != 0 && $k < 40
printf " u:%08x(%08x)", *(unsigned*)($o+12), $o
set $o = *(unsigned*)($o+20)
set $k = $k + 1
end
printf "\n"
set $o = *(unsigned*)0x6eb73080
set $k = 0
while $o != 0 && $k < 40
printf " s:%08x(%08x)", *(unsigned*)($o+12), $o
set $o = *(unsigned*)($o+20)
set $k = $k + 1
end
printf "\n"
continue
end
hbreak *0x6eb68940
commands
silent
printf "abort\n"
x/40xw $esp
continue
end
continue
