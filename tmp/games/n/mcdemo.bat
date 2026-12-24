@echo off
if "%JAVA%"=="" set JAVA=java
%JAVA% -Djava.library.path=natives %OPT% -jar MCDEMO.JAR --username Player --version 1.16.5 --gameDir . --assetsDir assets --assetIndex 1.16 --uuid 0 --accessToken 0 --userType legacy --versionType release --demo %1 %2 %3 %4 %5 %6 %7 %8 %9
