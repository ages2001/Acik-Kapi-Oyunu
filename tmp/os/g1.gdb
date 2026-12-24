set pagination off
set architecture i386
target remote 127.0.0.1:12399
hbreak *0x100ea0a
commands
silent
printf "OpenDesktopW = %x\n", $eax
cont
end
hbreak *0x100dc99
commands
silent
printf "window filled: %x hr %x\n", *(int*)($ebp+8), $eax
cont
end
hbreak *0x100dce7
commands
silent
printf "ReplaceIcon = %x\n", $eax
cont
end
hbreak *0x100dd1d
commands
silent
printf "next after %x\n", *(int*)($ebp+8)
cont
end
cont
