cd /home/claude/vm/N; source /home/claude/out/me/env.sh
$V off | tail -1; mcopy -o -i d351.raw@@32256 /tmp/net4/ls/RQ.EXE ::/; mdel -i d351.raw@@32256 ::/RQ.TXT 2>/dev/null; $V boot | tail -1
$V rex "D:\\RQ.EXE $1" >/dev/null; python3 -c "import time; time.sleep(45)"; $V get 'D:/RQ.TXT'
