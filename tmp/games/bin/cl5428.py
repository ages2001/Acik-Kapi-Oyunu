#!/usr/bin/env python3
"""cl5428.py VMDIR - make QEMU's running Cirrus card say it is a CL-GD5428 (test aid)

NT 3.1's cirrus.sys knows the CL-GD542x (CR27 = 88h..98h); QEMU's card is a
CL-GD5446 (CR27 = B8h) with the same registers for the 256-colour modes.
Finds the CRTC register file in the emulator's own memory (the standard text
mode values the VGA BIOS set) and changes the read-only ID register CR27."""
import os, re, subprocess, sys, time
vm = sys.argv[1]
t0 = time.time(); done = False
while time.time() - t0 < 40 and not done:
    p = subprocess.run(['pgrep', '-f', 'qemu-system.*file=%s/' % re.escape(vm)], capture_output=True, text=True).stdout.split()
    if not p: time.sleep(0.1); continue
    pid = p[0]
    try:
        mem = open('/proc/%s/mem' % pid, 'r+b', 0)
        for l in open('/proc/%s/maps' % pid):
            a, perm = l.split()[:2]; lo, hi = (int(x, 16) for x in a.split('-'))
            if 'rw' not in perm or hi - lo > 40 << 20: continue
            try: mem.seek(lo); b = mem.read(hi - lo)
            except OSError: continue
            for m in re.finditer(rb'[\x5f-\x61]\x4f.{5}\x1f.{16,24}', b, re.S):
                o = m.start()
                if o + 0x28 <= len(b) and b[o + 0x27] == 0xB8 and b[o + 9] in (0x4f, 0x4e, 0x40):
                    mem.seek(lo + o + 0x27); mem.write(b'\x98'); print('CR27 at %x: B8 -> 98 after %.1f s' % (lo + o + 0x27, time.time() - t0)); done = True
        mem.close()
    except (FileNotFoundError, ProcessLookupError, OSError) as e: pass
    time.sleep(0.15)
if not done: print('register file not found')
