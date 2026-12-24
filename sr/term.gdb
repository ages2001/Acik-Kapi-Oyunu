set architecture i386
set pagination off
set confirm off
target remote /home/claude/vm/C/gdb.sock
hbreak *0x771acb74
commands
  silent
  printf "TERMPROC esp=%08x cr3=%08x arg1=%08x arg2=%08x\n", $esp, $cr3, *(unsigned*)($esp+4), *(unsigned*)($esp+8)
  x/64xw $esp
  continue
end
hbreak *0x771ace40
commands
  silent
  printf "EXC cr3=%08x rec=%08x ctx=%08x\n", $cr3, *(unsigned*)$esp, *(unsigned*)($esp+4)
  x/6xw *(unsigned*)$esp
  x/6xw (*(unsigned*)($esp+4))+0xb4
  x/40xw *(unsigned*)((*(unsigned*)($esp+4))+0xc4)
  continue
end
continue
