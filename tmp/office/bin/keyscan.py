# which files in the guest's TEMP folder hold the key? names only (VM off or on; read only)
import subprocess, sys, os, tempfile, shutil
sys.path.insert(0, '/tmp/office/bin'); import glog
g = glog.secret(); f0 = [''.join(g), '-'.join(g)]; forms = [x.encode() for x in f0] + [x.lower().encode() for x in f0] + [x.encode('utf-16le') for x in f0]
t = tempfile.mkdtemp(dir='/dev/shm'); img = '/home/claude/vm/office/' + os.environ.get('CDISK', 'w31.raw') + '@@32256'
subprocess.run(['mcopy', '-n', '-s', '-i', img, '::/TEMP', t], capture_output=True); hits = []
for d, ds, fs in os.walk(t):
    for f in fs:
        if any(x in open(os.path.join(d, f), 'rb').read() for x in forms): hits.append(os.path.relpath(os.path.join(d, f), t))
shutil.rmtree(t); print('guest TEMP files with the key:', hits or 'none')
