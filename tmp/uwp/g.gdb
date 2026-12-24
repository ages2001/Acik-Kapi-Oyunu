set pagination off
set confirm off
handle SIGSTOP nostop noprint nopass
handle SIGSEGV SIGUSR1 SIGUSR2 SIGILL SIGFPE nostop noprint pass
break *(0x43146a)
continue
x/26wx *(int*)($ebp+8)
x/40wx $esp
bt 12
x/40wx $ebp
