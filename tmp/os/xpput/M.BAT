@echo off
regedit /s A:\M.REG
RUNDLL32.EXE USER32.DLL,UpdatePerUserSystemParameters ,1 ,True
