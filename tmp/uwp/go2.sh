# go2.sh SECS KEYS: run + problems + last lines + crash place in MUX
[ -z "$NB" ] && { cd /home/claude/wt/uwp; bash build/build.sh winrt 2>&1 | grep -i "error" | head -8 | grep . && exit 1; NB=1; }; NB=$NB WDBG="+loaddll,+seh,err+all" N=${N:-30} bash /tmp/uwp/r.sh $1 "$2" | grep -v "no such reso\|CBSPackageDet\|GetManagedRunt"; bash /tmp/uwp/bt.sh; tail -${T:-6} /tmp/uwp/c.txt | cut -c1-220
grep "dispatch_exception code=c0000005" /tmp/uwp/wc.log | tail -1 | cut -c1-120
A=$(grep "dispatch_exception code=c0000005" /tmp/uwp/wc.log | tail -1 | grep -o "addr=[0-9A-F]*" | cut -c6-)
[ -n "$A" ] && grep "Loaded L" /tmp/uwp/wc.log | grep -o '"[^"]*" at [0-9A-F]*' | python3 -c "
import sys
a=int('$A',16); b=None
for l in sys.stdin:
    n,x=l.rsplit(' at ',1); x=int(x,16)
    if x<=a and (b is None or x>b[0]): b=(x,n)
print('last access violation in',b[1][-40:],hex(a-b[0]))"
