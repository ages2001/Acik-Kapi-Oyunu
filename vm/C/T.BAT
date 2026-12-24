C:
cd \REXT
start /wait SPITEST.EXE
start /wait SPITEST.EXE s
copy SPISHIM.TXT SPISHIM1.TXT
set REX_UIFONT=Arial
start /wait SPITEST.EXE s
copy SPISHIM.TXT SPIARIAL.TXT
echo done > DONE.TXT
