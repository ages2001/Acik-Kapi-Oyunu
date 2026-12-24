set pagination off
set confirm off
handle SIGSTOP nostop noprint nopass
handle SIGSEGV SIGUSR1 SIGUSR2 SIGILL SIGFPE nostop noprint pass
break *(BASE+0x1c4cd7)
continue
printf "ENTER ecx=%x ret=%x\n", $ecx, *(int*)$esp
break *(BASE+0x1c4d25)
break *(BASE+0x1c4d51)
break *(BASE+0x1c4d81)
break *(BASE+0x1c4e80)
break *(BASE+0x1c4e82)
break *(BASE+0x1c4eb9)
break *(BASE+0x1c4dab)
set $n=0
while $n<6
continue
printf "AT %x eax=%x ecx=%x\n", $eip-BASE, $eax, $ecx
if $eip-BASE==0x1c4e80
x/2i $eax
x/s 0
end
set $n=$n+1
end
