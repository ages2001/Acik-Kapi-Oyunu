@echo off
for %%d in (C:\WXP C:\W2K) do attrib -r %%d\REX*.DLL
for %%d in (C:\WXP C:\W2K) do del %%d\REXSHIM.DLL
for %%d in (C:\WXP C:\W2K) do del %%d\REXUNI.DLL
for %%d in (C:\WXP C:\W2K) do del %%d\REXCORE.DLL
del C:\DSK.*
