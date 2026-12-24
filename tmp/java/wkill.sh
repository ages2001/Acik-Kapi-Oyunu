#!/bin/bash
# wkill.sh : ends the processes of my own Wine prefix (/tmp/java/wpfx) and no others
for p in /proc/[0-9]*; do { tr "\0" "\n" < $p/environ | grep -qx "WINEPREFIX=/tmp/java/wpfx" && kill ${p#/proc/}; } 2>/dev/null; done 2>/dev/null; true
