# stk.sh : the busy threads of the InstallShield engine
. /tmp/games/n/j.sh; export DDISK=e351.raw; $V get D:/I.TRC /tmp/java/i.txt
P=$(grep -a "process start.*IKernel.exe" /tmp/java/i.txt | tail -1 | grep -o "pid [0-9]*" | cut -c5-)
[ -n "$1" ] && P="$1"
$V fl /tmp/java/jt/STACKS.EXE; $V task "cmd /c A:\STACKS.EXE D:\ST.TXT $P"; sleep 12; $V get D:/ST.TXT /tmp/java/st.txt
python3 - <<'P'
import re
t=open('/tmp/java/st.txt').read(); print(t.count('-- tid'),'threads', re.findall('==== pid.*',t))
for x in t.split('-- tid ')[1:]:
    n=int(re.search(r'switches (\d+)',x)[1])
    if n>400 or 'cc37' in x: print(x[:2600]); print('=====')
P
