#!/bin/bash
# wc31.sh SRC.C OUT.EXE : a small window program for NT 3.1 and later (Open Watcom, version 3.10, linear)
export WATCOM=/opt/watcom PATH=/opt/watcom/binl64:$PATH INCLUDE=/opt/watcom/h:/opt/watcom/h/nt
T=$(mktemp -d); wcc386 -bt=nt -q -s -fo=$T/a.obj "$1" && wlink op quiet sys nt_win op nodefaultlibs runtime windows=3.10 name "$2" file $T/a.obj libpath /opt/watcom/lib386/nt libpath /opt/watcom/lib386 library kernel32,user32,gdi32,clib3r ; r=$?; rm -r $T; exit $r
