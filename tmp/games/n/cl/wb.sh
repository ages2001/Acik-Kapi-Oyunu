cd /tmp/games/mcw/mc; exec env -i HOME=/tmp/games/whome PATH=/usr/bin:/bin WINEPREFIX=/tmp/java/wpfx WINEARCH=win32 DISPLAY=:85 WINEDEBUG=-all timeout 100 /usr/lib/wine/wine ../J8/bin/java.exe "$@"
