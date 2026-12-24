# cw4.py - which message makes CreateWindowExW fail (NT 4.0 SP1): CLS=class name PN=process ; prints every message USER32 dispatches while such a window is made
import gdb, struct, os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
VM = os.environ.get('GVM', '/home/claude/vm/nt/nt4'); CLS = os.environ['CLS']; out = open(os.environ.get('OUT', '/tmp/nt/cw4.out'), 'w')
gdb.execute("target remote %s/gdb.sock" % VM); inf = gdb.selected_inferior()
def w(s): out.write(s + '\n'); out.flush()
def u32(a):
    try: return struct.unpack('<I', bytes(inf.read_memory(a, 4)))[0]
    except Exception: return 0
def ws(a):
    if a < 0x10000: return '#%d' % a
    try: return bytes(inf.read_memory(a, 120)).decode('utf-16le', 'replace').split('\0')[0]
    except Exception: return '?'
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
import json
A = json.load(open('/home/claude/out/nt/tools/nt4api.json')); CW = A['USER32!CREATEWINDOWEXW']
gdb.execute('hbreak *0x%x' % CW); n = 0
w('waiting')
while n < 60:
    gdb.execute('continue', to_string=True)
    if reg('eip') != CW: continue
    c = ws(u32(reg('esp') + 8)); n += 1
    if CLS not in c: continue
    esp = reg('esp'); ret = u32(esp); w('CreateWindowExW ex=%x %s style=%x parent=%x' % (u32(esp + 4), c, u32(esp + 16), u32(esp + 36)))
    gdb.execute('delete'); gdb.execute('hbreak *0x77e71315'); gdb.execute('hbreak *0x77e71317'); gdb.execute('hbreak *0x%x' % ret); k = 0
    while k < 400:
        gdb.execute('continue', to_string=True); k += 1; e = reg('eip'); s = reg('esp')
        if e == ret: w('CreateWindowExW -> %x' % reg('eax')); break
        if e == 0x77e71315: w('  msg hwnd=%x %x w=%x l=%x proc=%x (sp %x)' % (u32(s), u32(s + 4), u32(s + 8), u32(s + 12), reg('edx'), s))
        elif e == 0x77e71317: w('    -> %x (sp %x)' % (reg('eax'), s))
    break
w('end'); gdb.execute('delete'); gdb.execute('detach')
