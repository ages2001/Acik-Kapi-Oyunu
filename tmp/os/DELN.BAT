@echo off
for %%d in (C:\PROGRA~1\7-ZIP C:\PROGRA~1\NOTEPA~1 C:\WXP C:\W2K) do attrib -r %%d\REX*.DLL
for %%d in (C:\PROGRA~1\7-ZIP C:\PROGRA~1\NOTEPA~1 C:\WXP C:\W2K) do del %%d\REX*.DLL
