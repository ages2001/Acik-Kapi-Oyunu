set pagination off
set architecture i386
target remote 127.0.0.1:12399
hbreak *0x100d8f8
continue
printf "iat %x\n", *(int*)0x10012e4
x/12i *(int*)0x10012e4
