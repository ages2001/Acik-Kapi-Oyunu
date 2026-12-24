# hang.sh: who waits for whom in the hanging program on the VM (threads that are inside EnterCriticalSection)
cd /home/claude/wt/uwp; source /home/claude/out/uwp/env.sh; python3 tools/guestram.py dump $VM/q.sock /tmp/uwp/ram.bin 256 | tail -1
python3 - <<'P'
import mmap,struct,subprocess
f=open('/tmp/uwp/ram.bin','rb'); m=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ); best=(0,0)
for p in range(0,len(m),4096):
    v=struct.unpack_from('<I',m,p+0xC00)[0]
    if v&1 and (v&~0xfff)==p:
        n=subprocess.run(['python3','tools/guestram.py','mods','/tmp/uwp/ram.bin',hex(p)],capture_output=True,text=True).stdout.count('\n'); best=max(best,(n,p))
open('/tmp/uwp/cr3','w').write(hex(best[1])); print('CR3',hex(best[1]),'modules',best[0])
P
C=$(cat /tmp/uwp/cr3); python3 tools/guestram.py threads /tmp/uwp/ram.bin $C --tail 400 > /tmp/uwp/thr.txt 2>&1; grep "===" /tmp/uwp/thr.txt | cut -c1-90
