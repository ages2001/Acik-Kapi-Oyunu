# gr.sh SCRIPT DLL [SECS]: run APP under Wine with a gdb script put on it when DLL is there
(python3 /tmp/uwp/gdbw.py $2 60 $1 > /tmp/uwp/g.txt 2>&1 &) ; bash /tmp/uwp/calc.sh ${3:-60} /tmp/uwp/w1.png "S 1" >/dev/null 2>&1; grep -v "^\[New\|warning\|^$" /tmp/uwp/g.txt | cut -c1-200 | tail -40
