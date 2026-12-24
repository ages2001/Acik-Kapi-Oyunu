@echo off
set REX_TRACE=D:\SVC.TRC
C:\REXAPPS\REX\REXLDR.EXE D:\SVCQ.EXE clr_optimization_v2.0.50727_32 start
D:\PERF.EXE
D:\AED.EXE -crash
