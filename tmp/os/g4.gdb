set pagination off
set architecture i386
target remote 127.0.0.1:12399
set $n = 0
while $n < 12
  hbreak *0x100ea0a
  printf "eip %x esp %x ebp %x cs %x\n", $eip, $esp, $ebp, $cs
  stepi 7000
  delete
  set $n = $n + 1
end
