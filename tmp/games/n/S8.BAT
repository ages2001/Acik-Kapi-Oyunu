@echo off
del D:\T.TRC
set REX_TRACE=D:\T.TRC
set GDK_WIN32_TABLET_INPUT_API=none
set GDK_DEBUG=events
D:
cd \G\QEMU
C:\REXAPPS\REX\REXLDR.EXE QEMU-S~1.EXE -L share -m 16 -accel tcg -fda FDBOOT.IMG -boot a -net none > D:\GDK.TXT 2>&1
