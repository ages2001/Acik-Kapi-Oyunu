set pagination off
set architecture i386
set confirm off
target remote /home/claude/vm/games/gdb.sock
hbreak *0x41f63b
commands
silent
set $rh = *(unsigned*)0x4585d4
printf "active %08x  rh+c %08x +10 %08x +14 %08x\n", $eax, *(unsigned*)($rh+0xc), *(unsigned*)($rh+0x10), *(unsigned*)($rh+0x14)
continue
end
hbreak *0x41f6ab
commands
silent
printf "key -> %x (edi %x)\n", $ax, $edi
continue
end
continue
