#!/bin/bash
env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/apps/wpfx WINEARCH=win32 /usr/lib/wine/wineserver -k
