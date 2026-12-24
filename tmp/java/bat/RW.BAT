d:
cd \JT
A:\RUNWAIT D:\JT\RW1.TXT cmd /c exit 7
A:\RUNWAIT D:\JT\RW2.TXT D:\J8\BIN\JAVA.EXE -cp JT.JAR nosuchclass
cmd /c exit 7
if errorlevel 7 echo seven > RW3.TXT
if not errorlevel 7 echo less than seven > RW3.TXT
echo end >> RW3.TXT
