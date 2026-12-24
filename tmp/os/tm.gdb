set pagination off
set architecture i386
target remote 127.0.0.1:12399
hbreak *0x100a49f
commands
silent
printf "SIZE this %x\n", $esi
if $esi == 0
x/220xw $esp
detach
quit
end
continue
end
continue
