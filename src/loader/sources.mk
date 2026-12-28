# REXLDR.EXE - launcher (links the import patcher + common runtime)
SRC="rexldr.c rexpkg.c rexsys.c rexcom.c rexwatch.c rexis5.c ../core/rexpe.c ../setup/rexshort.c"
KIND=exe
GUI=1
OUT=REXLDR
RC="res/rexldr.rc"
LIBS="-lkernel32 -luser32"
