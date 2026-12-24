@echo off
D:
cd \MC1165
set REX_TRACE=D:\T.TRC
del D:\T.TRC
set ALSOFT_CONF=D:\JT\AL1.INI
C:\REXAPPS\REX\REXLDR.COM D:\J8\BIN\JAVA.EXE -Djava.library.path=natives -Xmx560m -Xms560m -Dlog4j.configurationFile=file:///D:/JT/L4J.XML -verbose:gc -Xloggc:D:\JT\MC4GC.TXT -jar MCDEMO.JAR --username Player --version 1.16.5 --gameDir . --assetsDir assets --assetIndex 1.16 --uuid 0 --accessToken 0 --userType legacy --versionType release --demo --width 640 --height 400 > D:\JT\MC4.TXT 2>&1
