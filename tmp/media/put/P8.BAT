@echo off
D:
cd \MED
set WINETEST_PLATFORM=wine
del DONE.TXT
C:\REXAPPS\REX\REXLDR.COM D:\MED\QUARTZ_T.EXE filtergraph > Q5.TXT
echo done > DONE.TXT
