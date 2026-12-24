set pagination off
set confirm off
set architecture i386
target remote /home/claude/vm/games/gdb.sock
hbreak *0x80116a16
continue
delete
watch *(int*)0x801981d0
set $n=0
while $n < 60
continue
printf "HIT %d eip=%08x val=%08x prev-ret: ", $n, $eip, *(int*)0x801981d0
x/6xw $esp
if *(int*)0x801981d0 >= 0 && *(int*)0x801981d0 < 0x1000
info registers eax ebx ecx edx esi edi ebp esp eip
x/12i $eip-24
x/40xw $esp
x/16xw 0x801981a0
set $n = 1000
end
set $n = $n+1
end
detach
