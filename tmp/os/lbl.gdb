set pagination off
set architecture i386
target remote 127.0.0.1:12398
define tr
  hbreak *$arg0
  commands
    silent
    printf "%x: eax %x ebx %x [40]=%x\n", $eip, $eax, $ebx, *(int*)($ebp-0x40)
    continue
  end
end
tr 0x43f940
tr 0x43efdf
tr 0x43f029
tr 0x43f076
tr 0x43f098
tr 0x43f516
tr 0x43f566
tr 0x43f5d3
tr 0x43f946
continue
