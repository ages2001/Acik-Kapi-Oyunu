set pagination off
set architecture i386
target remote 127.0.0.1:12399
hbreak *0x76a172d6
commands
silent
printf "SET h %x\n", *(int*)($esp+4)
x/11xw *(int*)($esp+8)
x/40xw $esp
continue
end
hbreak *0x76a188a6
commands
silent
printf "GET ra %x h %x\n", *(int*)$esp, *(int*)($esp+4)
x/11xw *(int*)($esp+8)
x/24xw $esp
continue
end
continue
