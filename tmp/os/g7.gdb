set pagination off
set architecture i386
target remote 127.0.0.1:12399
hbreak *0x3c5023fd
continue
set $p = $esp - 0x1000
set $e = $esp + 0x1800
set $ip = 0
while $p < $e && $ip == 0
  if *(unsigned int*)$p == 0xc0000005 && *(int*)($p+4) == 0 && *(int*)($p+8) == 0 && *(int*)($p+16) == 2
    set $ip = *(unsigned int*)($p+12)
    set $rec = $p
  end
  set $p = $p + 4
end
set $c = $rec + 0x1c
printf "ip %x ctx flags %x eip %x\n", $ip, *(int*)$c, *(int*)($c+0xb8)
set $sp = *(unsigned int*)($c+0xc4)
x/14i $ip
printf "BYTES\n"
x/64bx $ip - 48
printf "STACK\n"
x/72wx $sp
detach
