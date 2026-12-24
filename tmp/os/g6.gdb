set pagination off
set architecture i386
target remote 127.0.0.1:12399
hbreak *0x3c5023fd
continue
printf "esp %x\n", $esp
set $p = $esp - 0x3000
set $e = $esp + 0x1800
set $n = 0
while $p < $e
  if *(unsigned int*)$p == 0xc0000005
    printf "RECORD at %x flags %x next %x addr %x n %x info %x %x\n", $p, *(int*)($p+4), *(int*)($p+8), *(int*)($p+12), *(int*)($p+16), *(int*)($p+20), *(int*)($p+24)
  end
  if *(unsigned int*)$p == 0x1003f || *(unsigned int*)$p == 0x10007 || *(unsigned int*)$p == 0x1001f || *(unsigned int*)$p == 0x10017
    printf "CONTEXT? at %x eip %x esp %x ebp %x eax %x ebx %x ecx %x edx %x esi %x edi %x\n", $p, *(int*)($p+0xb8), *(int*)($p+0xc4), *(int*)($p+0xb4), *(int*)($p+0xb0), *(int*)($p+0xa4), *(int*)($p+0xac), *(int*)($p+0xa8), *(int*)($p+0xa0), *(int*)($p+0x9c)
  end
  set $p = $p + 4
end
detach
