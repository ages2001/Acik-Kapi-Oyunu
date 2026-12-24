#!/usr/bin/env python3
"""killat.py SECS : waits until Setup has rolled back its last package, then ends it (A:\\KILL.EXE PID) before it touches the others.  Nothing of the log is shown or kept."""
import subprocess, sys, time, re
V = ['python3', '/tmp/office/bin/vm.py']
def log():
    b = subprocess.run(V + ['get', 'C:/TEMP/SETUPE~8.LOG'], capture_output=True).stdout
    return b.decode('utf-16le', 'replace') if b[1:2] == b'\0' or b[:2] == b'\xff\xfe' else b.decode('latin1')
def marks(t): return t.count('Returned from OMsiInstaller'), t.count('rolled back'), t.count('Failed to install')
m0 = marks(log()); t0 = time.time(); print('now', m0, flush=True)
while time.time() - t0 < float(sys.argv[1]):
    m = marks(log())
    if m != m0:
        print('changed to', m, time.strftime('%H:%M:%S'), flush=True)
        subprocess.run(V + ['run', 'A:\\KILL.EXE 75']); print('KILL started', time.strftime('%H:%M:%S'), flush=True); break
    time.sleep(1.5)
else: print('nothing yet')
