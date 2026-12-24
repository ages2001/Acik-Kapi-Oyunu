d:
cd \MC1165
set ALSOFT_CONF=D:\JT\AL1.INI
set JAVA=C:\REXAPPS\REX\REXLDR.COM D:\J8\BIN\JAVA.EXE
set OPT=-Xmx560m -Xms560m -Dlog4j.configurationFile=file:///D:/JT/L4J.XML -verbose:gc -Xloggc:D:\JT\MC4GC.TXT
MCDEMO.BAT --width 640 --height 400 > D:\JT\MC4.TXT 2>&1
