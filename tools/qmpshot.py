#!/usr/bin/env python3
# qmpshot.py - connect to a QEMU QMP unix socket and dump the screen to PPM
import socket, json, sys, time
sock_path, out = sys.argv[1], sys.argv[2]
s = socket.socket(socket.AF_UNIX); s.connect(sock_path)
f = s.makefile('rwb', buffering=0)
def cmd(obj):
    f.write((json.dumps(obj)+"\r\n").encode());
    return f.readline()
print("greeting:", f.readline().decode(errors='replace').strip()[:80])
cmd({"execute":"qmp_capabilities"})
time.sleep(0.3)
r = cmd({"execute":"screendump","arguments":{"filename":out}})
print("screendump:", r.decode(errors='replace').strip()[:120])
time.sleep(0.5)
s.close()
