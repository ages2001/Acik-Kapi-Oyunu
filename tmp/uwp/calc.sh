#!/bin/bash
# calc.sh SECONDS SHOT [keys] : the installed Calculator under Wine; the trace, filtered, into /tmp/uwp/c.txt
cd /tmp/uwp/wpfx/drive_c/T; pgrep -f "Xvfb :97" >/dev/null || (setsid Xvfb :97 -screen 0 800x600x24 >/dev/null 2>&1 & sleep 1)
bash /tmp/uwp/wc.sh ${1:-25} ${2:-/tmp/uwp/w1.png} "$3" -- 'C:\REXAPPS\REX\REXLDR.EXE' "C:\\REXAPPS\\${APP:-WINDOWSC}\\REXAPPX.XML"
F="\bT|no|long name\|\.get_\|PackageDep\|ECC8691B\|11D3B13A\|00000003-0000\|GetKeyState\|read as it was\|PropertyMetadata\|DependencyPropertyStatics.Register"; grep -v "$F" TR.TXT | grep -v " \.\.\.$" | sed 's/^\[[0-9]* pid [0-9]*\( tid [0-9]*\)\?\] //' > /tmp/uwp/c.txt; wc -l TR.TXT /tmp/uwp/c.txt | head -2
