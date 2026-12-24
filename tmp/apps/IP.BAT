@echo off
ipconfig /all > A:\IP.TXT
net start >> A:\IP.TXT
route print >> A:\IP.TXT
ping -n 2 10.0.2.2 >> A:\IP.TXT
dir C:\WINNT31\system32\drivers >> A:\IP.TXT
net config rdr >> A:\IP.TXT
echo end > A:\END.TXT
