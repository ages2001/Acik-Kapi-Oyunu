# sm.sh SYS PROG...  : the probe natively and through REX, disk 0
source /home/claude/out/nt/env.sh; export SYS=$1; N=${2:-0}
$V run "D:\\R\\SMARTST.EXE D:\\SM0.TXT $N"; sleep 6; $V run "D:\\T.BAT D:\\R\\SMARTST.EXE D:\\SM1.TXT $N"; sleep 10
for f in SM0 SM1; do rm -f /tmp/os/$f.txt; for i in 1 2 3 4 5 6 7 8 9 10; do $V get D:/$f.TXT /tmp/os/$f.txt 2>/dev/null; grep -q "^end" /tmp/os/$f.txt 2>/dev/null && break; sleep 3; done; echo "== $f"; cat /tmp/os/$f.txt; done
