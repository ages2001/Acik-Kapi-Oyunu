cd /home/claude/vm/N || exit 1
source /home/claude/out/me/env.sh
$V off | tail -1; I="-i d351.raw@@32256"
mattrib $I -h ::/NET4/_REXLFN.TXT 2>/dev/null; mdeltree $I ::/NET4; mdel $I ::/M4.LOG ::/M4.TXT 2>/dev/null; mdeltree -i w31.raw@@32256 ::/E2E808~1
python3 /home/claude/sr/tools/lfncp.py d351.raw@@32256 /tmp/net4/full ::/NET4
mdir $I ::/NET4 | grep -i "msi\|mzz\|setup"
printf '@echo off\r\nset TEMP=D:\\TMP\r\nset TMP=D:\\TMP\r\nC:\\REXAPPS\\REX\\REXLDR.EXE C:\\REXAPPS\\REX\\MSI\\MSIEXEC.EXE /i D:\\NET4\\NETFX_~1.MSI EXTUI=1 /qn /l*v D:\\M4.LOG\r\necho %%ERRORLEVEL%% > D:\\M4.TXT\r\n' > /tmp/net4/M4.BAT; mcopy -o $I /tmp/net4/M4.BAT ::/
$V deploy | tail -1; $V boot | tail -1; $V run 'D:\M4.BAT' >/dev/null
