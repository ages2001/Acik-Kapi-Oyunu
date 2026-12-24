# lowfix.py IMG ::/DIR : the maps of a copied tree get the lines REX itself writes for 8.3 names in small letters (vm.py's `tree` leaves them out)
import subprocess, sys, tempfile, os
img, top = sys.argv[1], sys.argv[2].rstrip('/')
UP = {'LICENSE', 'NOTICE', 'README', 'VERSION.TXT', 'META-INF'}
r = subprocess.run(['mdir', '-i', img, '-/', '-b', top], capture_output=True).stdout.decode('latin1').split('\n')
d = {}
for l in r:
    l = l.strip()
    if not l: continue
    p = l.rstrip('/'); a, b = p.rsplit('/', 1)
    d.setdefault(a, []).append(b)
    if l.endswith('/'): d.setdefault(p, [])
t = tempfile.mkdtemp(); n = 0
for k, v in d.items():
    if not k.upper().startswith(top.upper()): continue
    old = subprocess.run(['mtype', '-i', img, k + '/_REXLFN.TXT'], capture_output=True).stdout
    have = {x.split(b'\t')[0].decode('latin1').upper() for x in old.split(b'\r\n') if b'\t' in x}
    add = [x for x in v if x.upper() not in have and x.upper() not in UP and '~' not in x and x.upper() != '_REXLFN.TXT' and x.lower() != x.upper()]
    if not add: continue
    f = t + '/m'; open(f, 'wb').write(old + ''.join('%s\t%s\r\n' % (x.upper(), x.lower()) for x in add).encode('latin1')); n += len(add)
    subprocess.run(['mcopy', '-o', '-i', img, f, k + '/_REXLFN.TXT'], check=True)
print(len(d), 'folders,', n, 'names')
