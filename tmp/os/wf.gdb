set pagination off
set architecture i386
target remote 127.0.0.1:12399
set $n = 0
hbreak *0x100b008
commands
silent
printf "FMT mask %08x eff %08x size %d cs %d face", *(int*)($ebp-0x68), *(int*)($ebp-0x64), *(int*)($ebp-0x60), *(unsigned char*)($ebp-0x54)
x/6xw $ebp-0x52
printf " fonts %d\n", *(int*)($esi+0x100)
set $n = $n + 1
if $n > 6
detach
quit
end
continue
end
continue
