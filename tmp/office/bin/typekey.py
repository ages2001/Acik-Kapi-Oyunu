# types the product key of the user's own Office package into Setup's key field: read from the user's file each time, never printed or stored
import re, socket, json, sys, time
t = open('/tmp/office/o12/Product Key.txt', 'rb').read()
t = t.decode('utf-16') if t[:2] in (b'\xff\xfe', b'\xfe\xff') else t.decode('latin1')
m = re.search(r'([A-Za-z0-9]{5})-([A-Za-z0-9]{5})-([A-Za-z0-9]{5})-([A-Za-z0-9]{5})-([A-Za-z0-9]{5})', t) or re.search(r'\b([A-Za-z0-9]{5}) ?([A-Za-z0-9]{5}) ?([A-Za-z0-9]{5}) ?([A-Za-z0-9]{5}) ?([A-Za-z0-9]{5})\b', t)
if not m: sys.exit('the file holds no 25 character key')
k = ''.join(m.groups()).lower()
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f = s.makefile('rw'); f.readline()
def c(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return
c("qmp_capabilities")
gap = 0.25
if len(sys.argv) > 3 and sys.argv[2] == 'again':      # empty the field, then type with so many seconds between the keys
    gap = float(sys.argv[3]); c('human-monitor-command', **{'command-line': 'sendkey end'}); time.sleep(gap)
    for i in range(32): c('human-monitor-command', **{'command-line': 'sendkey backspace'}); time.sleep(gap / 2)
    time.sleep(3)
if len(sys.argv) > 2 and sys.argv[2] == 'last':      # only the last character again
    c('human-monitor-command', **{'command-line': 'sendkey backspace'}); time.sleep(1.5); k = k[-1]
for ch in k: c("human-monitor-command", **{"command-line": "sendkey " + ch}); time.sleep(gap)
print('typed 25 characters')
