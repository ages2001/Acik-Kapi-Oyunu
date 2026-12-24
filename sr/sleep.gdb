set architecture i386
set pagination off
set confirm off
target remote /home/claude/vm/C/gdb.sock
hbreak *0x7788a3e0
commands
  silent
  printf "SLEEP cr3=%08x esp=%08x ms=%d ret=%08x\n", $cr3, $esp, *(unsigned*)($esp+4), *(unsigned*)$esp
  x/96xw $esp
  continue
end
hbreak *0x76a0f7f6
commands
  silent
  printf "WAITMSG cr3=%08x esp=%08x ret=%08x\n", $cr3, $esp, *(unsigned*)$esp
  x/64xw $esp
  continue
end
hbreak *0x76a045a6
commands
  silent
  printf "GETMSGW cr3=%08x esp=%08x ret=%08x\n", $cr3, $esp, *(unsigned*)$esp
  x/48xw $esp
  continue
end
continue
