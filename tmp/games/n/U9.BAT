@echo off
md D:\WC
copy A:\U8.EXE D:\WC
copy A:\MSVCRT.DLL D:\WC
set REX_TRACE=D:\T.TRC
del D:\T.TRC
del D:\U8.TXT
D:
cd \WC
C:\REXAPPS\REX\REXLDR.EXE D:\WC\U8.EXE
