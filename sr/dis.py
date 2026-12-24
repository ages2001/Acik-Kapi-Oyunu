#!/usr/bin/env python3
"""dis.py FILE START END - disassemble a range of an x86 PE (addresses with the image base, hex), naming imported functions and exports"""
import sys, subprocess, re, tempfile, os, pefile
f, a, b = sys.argv[1], int(sys.argv[2], 16), int(sys.argv[3], 16)
p = pefile.PE(f); base = p.OPTIONAL_HEADER.ImageBase; m = p.get_memory_mapped_image()
imp = {i.address: '%s!%s' % (e.dll.decode(), i.name.decode() if i.name else '#%d' % i.ordinal) for e in getattr(p, 'DIRECTORY_ENTRY_IMPORT', []) for i in e.imports}
for e in getattr(p, 'DIRECTORY_ENTRY_DELAY_IMPORT', []):
    for i in e.imports: imp[i.address] = 'delay %s!%s' % (e.dll.decode(), i.name.decode() if i.name else '#%d' % i.ordinal)
exp = {base + e.address: e.name.decode() for e in p.DIRECTORY_ENTRY_EXPORT.symbols if e.name} if hasattr(p, 'DIRECTORY_ENTRY_EXPORT') else {}
if a < base: a += base; b += base
t = tempfile.NamedTemporaryFile(delete=False); t.write(m); t.close()
o = subprocess.run(['objdump', '-D', '-b', 'binary', '-mi386', '-Mintel', '--adjust-vma=%#x' % base, '--start-address=%#x' % a, '--stop-address=%#x' % b, t.name], capture_output=True, text=True).stdout
os.unlink(t.name)
for l in o.splitlines()[7:]:
    q = l.split('\t'); s = q[0].strip() + ' ' + (q[2] if len(q) > 2 else ''); n = ''
    v = int(q[0].strip().rstrip(':'), 16) if re.match(r'\s*[0-9a-f]+:', q[0]) else 0
    if v in exp: print('--- ' + exp[v])
    g = re.search(r'ds:0x([0-9a-f]+)', s)
    if g and int(g[1], 16) in imp: n = imp[int(g[1], 16)]
    g = re.search(r'(?:call|jmp)\s+0x([0-9a-f]+)', s)
    if g:
        x = int(g[1], 16)
        if x in exp: n = exp[x]
        elif 0 < x - base < len(m) - 6 and m[x - base:x - base + 2] == b'\xff\x25': n = imp.get(int.from_bytes(m[x - base + 2:x - base + 6], 'little'), '?')
    for h in re.findall(r'(?:push|mov\s+\w+,)\s*0x([0-9a-f]{5,8})$', s):
        x = int(h, 16) - base
        if 0 < x < len(m) - 4:
            z = m[x:x + 60].split(b'\0')[0]; u = m[x:x + 120].decode('utf-16le', 'replace').split('\0')[0]
            if len(z) > 3 and all(32 <= c < 127 for c in z): n = '"%s"' % z.decode()
            elif len(u) > 3 and all(' ' <= c <= '~' for c in u): n = 'L"%s"' % u
    print(s + ('   ; ' + n if n else ''))
