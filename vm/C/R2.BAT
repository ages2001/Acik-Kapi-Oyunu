C:\REXT\ILTEST.EXE C:\REXT\IL0.TXT
C:\REXT\ILTEST.EXE C:\REXT\IL1.TXT s
del D:\Firefox\REXCORE.DLL
del D:\Firefox\REXSHIM.DLL
dir D:\Firefox\_REX > C:\REXT\DREX.TXT
copy D:\Firefox\_REX\*.* D:\Firefox >> C:\REXT\DREX.TXT
echo y | del D:\Firefox\_REX\*.*
set REX_TRACE=C:\REXT\TRACE2.TXT
set TEMP=D:\TEMP
set TMP=D:\TEMP
C:\REX\REXLDR.EXE D:\Firefox\firefox.exe
dir D:\Firefox\REX*.* >> C:\REXT\DREX.TXT
