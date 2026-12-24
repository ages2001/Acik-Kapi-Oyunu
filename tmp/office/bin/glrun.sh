#!/bin/bash
# glrun.sh MESA(0/1) PROG ARGS : as glwine.sh, REX_GL_MESA set
cd /tmp/office/gl; m=$1; shift; exec env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/office/wpfx WINEARCH=win32 DISPLAY=:78 WINEDEBUG=${WD:--all} REX_GL_MESA=$m WINEDLLOVERRIDES="winebrowser.exe=d;opengl32=n" /usr/lib/wine/wine "$@"
