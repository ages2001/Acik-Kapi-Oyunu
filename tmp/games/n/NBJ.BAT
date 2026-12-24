@echo off
del D:\NB.OUT
set REX_TRACE=D:\T.TRC
del D:\T.TRC
D:
cd \NB\BIN
set P=D:\NB\platform\lib
C:\REXAPPS\REX\REXLDR.COM D:\J8\BIN\JAVA.EXE -Xss2m -Xms32m -Xmx256m -Dsun.java2d.noddraw=true -Dsun.zip.disableMemoryMapping=true -Dnetbeans.logger.console=true -Dnetbeans.home=D:\NB\platform -Djdk.home=D:\J8 -Dnetbeans.dirs=D:\NB\nb;D:\NB\ide;D:\NB\extide;D:\NB\java;D:\NB\apisupport;D:\NB\websvccommon;D:\NB\profiler;D:\NB\harness;D:\NB\javafx -cp %P%\boot.jar;%P%\org-openide-modules.jar;%P%\org-openide-util-lookup.jar;%P%\org-openide-util-ui.jar;%P%\org-openide-util.jar org.netbeans.Main --userdir D:\NBU --cachedir D:\NBC --branding nb > D:\NB.OUT 2>&1
echo exit code %ERRORLEVEL% >> D:\NB.OUT
pause
