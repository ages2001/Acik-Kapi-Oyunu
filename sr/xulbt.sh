# xulbt.sh FROM TO : names for the XUL.DLL addresses of these lines of /tmp/ff.thr
cd /tmp/net4/w/xul; A=$(sed -n $1,$2p /tmp/ff.thr | command grep -oiE "xul.dll\+[0-9a-f]+" | sed 's/.*+//' | awk '!s[$0]++' | head -${3:-60} | while read a; do printf '%x ' $((0x$a-1)); done)
python3 -I /home/claude/sr/mozsym.py xul.pdb 19BA147F45D50C654C4C44205044422E1 xul.sym $A > sy.txt; for a in $A; do command grep "^$a " sy.txt; done | command grep -v "? \[\]" | cut -c1-190
