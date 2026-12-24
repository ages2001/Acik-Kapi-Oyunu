set pagination off
set architecture i386
target remote 127.0.0.1:12399
hbreak *0x76a173e6
commands
silent
if (*(unsigned int*)($esp+8) > 0x10000)
printf "CWEX ra %x ex %x cls %c%c%c%c st %x  x %x y %x cx %x cy %x\n", *(int*)$esp, *(int*)($esp+4), *(char*)(*(int*)($esp+8)), *(char*)(*(int*)($esp+8)+2), *(char*)(*(int*)($esp+8)+4), *(char*)(*(int*)($esp+8)+6), *(int*)($esp+16), *(int*)($esp+20), *(int*)($esp+24), *(int*)($esp+28), *(int*)($esp+32)
end
continue
end
hbreak *0x76a172d6
commands
silent
printf "SWPLACE ra %x h %x\n", *(int*)$esp, *(int*)($esp+4)
continue
end
hbreak *0x76a08506
commands
silent
printf "SWPOS ra %x h %x after %x  %d %d %d %d fl %x\n", *(int*)$esp, *(int*)($esp+4), *(int*)($esp+8), *(int*)($esp+12), *(int*)($esp+16), *(int*)($esp+20), *(int*)($esp+24), *(int*)($esp+28)
continue
end
hbreak *0x76a0aae6
commands
silent
printf "MOVE ra %x h %x  %d %d %d %d\n", *(int*)$esp, *(int*)($esp+4), *(int*)($esp+8), *(int*)($esp+12), *(int*)($esp+16), *(int*)($esp+20)
continue
end
continue
