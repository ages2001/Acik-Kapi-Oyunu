set pagination off
set architecture i386
target remote 127.0.0.1:12399
hbreak *0x100ea0a
hbreak *0x100dbb1
hbreak *0x100db0d
hbreak *0x100d8fe
set $n = 0
while $n < 40
  continue
  printf "at %x eax %x ebx %x\n", $eip, $eax, $ebx
  set $n = $n + 1
end
