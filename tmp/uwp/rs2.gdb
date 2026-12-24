set pagination off
set confirm off
handle SIGSTOP nostop noprint nopass
handle SIGSEGV SIGUSR1 SIGUSR2 SIGILL SIGFPE nostop noprint pass
break *(BASE+0x1c4cd7)
continue
printf "ENTER ecx=%x ret=%x\n", $ecx, *(int*)$esp
break *(BASE+0x9243)
break *(BASE+0x924f)
break *(BASE+0x9252)
break *(BASE+0x9280)
set $n=0
while $n<6
continue
printf "AT %x eax=%x\n", $eip-BASE, $eax
if $eip-BASE==0x924f
x/7wx $edi
x/32hx $edi+0x1c
end
set $n=$n+1
end
