set pagination off
set architecture i386
target remote 127.0.0.1:12399
hbreak *0x100d928
hbreak *0x100d992
hbreak *0x100d8fe
hbreak *0x100ecab
set $n = 0
while $n < 14
  continue
  printf "at %x eax %x\n", $eip, $eax
  set $n = $n + 1
end
