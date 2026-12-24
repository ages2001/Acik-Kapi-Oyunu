#!/bin/bash
# glwine.sh PROG ARGS : a program in /tmp/office/gl under my Wine with the new OPENGL32.DLL
cd /tmp/office/gl; exec env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/office/wpfx WINEARCH=win32 DISPLAY=:78 WINEDEBUG=${WD:--all} WINEDLLOVERRIDES="winebrowser.exe=d;opengl32=n" /usr/lib/wine/wine "$@"
