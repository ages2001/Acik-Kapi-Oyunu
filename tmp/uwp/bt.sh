# bt.sh: the crash in /tmp/uwp/c.txt with names (REXWRT)
grep -m1 "CRASH code" /tmp/uwp/c.txt | cut -c1-140; { grep -m1 "CRASH code.*REXWRT" /tmp/uwp/c.txt | grep -o "DLL+[0-9a-f]*" | cut -c5-; grep "CRASH stack.*REXWRT.DLL" /tmp/uwp/c.txt | grep -o "DLL+[0-9a-f]*" | cut -c5- | head -${1:-24}; } | while read a; do python3 /tmp/uwp/wm.py $a 2>/dev/null | cut -d' ' -f2,3; done | tr '\n' ';'; echo
