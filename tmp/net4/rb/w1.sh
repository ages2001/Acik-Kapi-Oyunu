export W="env -i HOME=/tmp/media/whome PATH=/usr/bin:/bin WINEPREFIX=/tmp/media/wpfx WINEARCH=win32 WINEDEBUG=-all WINEDLLOVERRIDES=msi=n timeout 120 /usr/lib/wine/wine"
cp /home/claude/RetroExtender/runtime/rosrt/msi.dll /tmp/media/wpfx/drive_c/windows/system32/msi.dll
$W msiexec /qn /l*v 'Z:\tmp\net4\rb\l.txt' /i 'Z:\tmp\net4\rb\f.msi'; echo $?; tail -25 l.txt
cp msi.orig.dll /tmp/media/wpfx/drive_c/windows/system32/msi.dll
