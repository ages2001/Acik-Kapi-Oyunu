#!/bin/bash
# wc.sh SECONDS SHOT "xdotool words, 'S n' waits; '' none" -- command: runs under Wine (as NT 4.0) with REX's trace in C:\T\TR.TXT, takes a picture, ends it (KEEP=1: stays)
n=$1; s=$2; keys=$3; shift 4; export DISPLAY=${DSP:-:97}; rm -f /tmp/uwp/wpfx/drive_c/T/TR.TXT
W="env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/uwp/wpfx WINEARCH=win32 DISPLAY=${DSP:-:97} WINEDEBUG=${WDBG:--all} WINEDLLOVERRIDES=mscoree=;mshtml=;combase=;dwmapi=;uxtheme=;ole32=n;riched20=n,b;dwrite=;combasx=n;d2d1="
$W REX_XTREE=1 'REX_TRACE=C:\T\TR.TXT' setsid /usr/lib/wine/wine "$@" > /tmp/uwp/wc.log 2>&1 &
python3 - "$n" "$keys" <<'P'
import sys,time,subprocess
t=time.time(); 
for c in sys.argv[2].split(';'):
    c=c.split()
    if not c: continue
    if c[0]=='S': time.sleep(float(c[1]))
    elif c[0]=='P': subprocess.run(['import','-window','root','/tmp/uwp/'+c[1]+'.png'])
    else: subprocess.run(['xdotool']+c)
time.sleep(max(0,float(sys.argv[1])-(time.time()-t)))
P
import -window root $s
[ -n "$KEEP" ] || $W /usr/lib/wine/wineserver -k
