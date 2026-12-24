@echo off
regedit /e A:\OLD.REG HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Applets\Wordpad\Options
regedit /s A:\WP0.REG
A:\GWPTST.EXE A:\N.TXT
start wordpad
exit
