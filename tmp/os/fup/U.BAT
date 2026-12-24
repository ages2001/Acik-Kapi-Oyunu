@echo off
attrib -r C:\REXAPPS\REX\*.*
C:\WINDOWS\COMMAND\EXTRACT.EXE /Y /E /L C:\REXAPPS\REX A:\S.CAB
C:
for %%d in (WXP W2K PROGRA~1\7-ZIP PROGRA~1\NOTEPA~1) do attrib -r C:\%%d\REX*.DLL
for %%d in (WXP W2K PROGRA~1\7-ZIP PROGRA~1\NOTEPA~1) do del C:\%%d\REX*.DLL
cd \REXAPPS\REX
for %%f in (REXSHIM.DLL REXLDR.EXE REXCORE.DLL REXUNI.DLL) do copy /b %%f+,,
echo ok > C:\UPOK%1.TXT
exit
