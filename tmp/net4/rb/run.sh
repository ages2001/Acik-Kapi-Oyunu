export W="env -i HOME=/tmp/media/whome PATH=/usr/bin:/bin WINEPREFIX=/tmp/media/wpfx WINEARCH=win32 WINEDEBUG=${WD:--all} WINEDLLOVERRIDES=msi=n timeout 120 /usr/lib/wine/wine"
C=/tmp/media/wpfx/drive_c
show() { echo "-- $1"; for f in old.txt fresh.txt v.dll; do printf "%s: " $f; [ -f $C/RBT/$f ] && (head -c 20 $C/RBT/$f | tr -d '\0\n' | head -c 12; echo " $(stat -c %s $C/RBT/$f)") || echo none; done; $W reg query 'HKLM\Software\RBT' 2>/dev/null | tr -d '\r' | grep REG_; ls -a $C/Config.Msi 2>/dev/null; }
cp $1 $C/windows/system32/msi.dll; $W msiexec /qn /x "Z:\\tmp\\net4\\rb\\g.msi"; echo "clean: $?"; mkdir -p $C/RBT; echo OLD > $C/RBT/old.txt; rm -f $C/RBT/fresh.txt; cp /tmp/net4/x/mscoreei.dll $C/RBT/v.dll
cp $1 $C/windows/system32/msi.dll
$W reg delete 'HKLM\Software\RBT' /f >/dev/null 2>&1; $W reg add 'HKLM\Software\RBT' /v shared /d OLD /f >/dev/null 2>&1
show before
$W msiexec /qn /i 'Z:\tmp\net4\rb\f.msi'; echo "failing one: $?"; show "after the failed one"
$W msiexec /qn /i 'Z:\tmp\net4\rb\g.msi'; echo "good one: $?"; show "after the good one"
$W msiexec /qn /x 'Z:\tmp\net4\rb\g.msi'; echo "removal: $?"; show "after removal"
