# fetch a project's source files one by one from raw.githubusercontent.com: names given on stdin, then everything they #include
import re, sys, os, urllib.request, posixpath
base, out = sys.argv[1], sys.argv[2]
todo = [l.strip() for l in sys.stdin if l.strip()]; seen = set(); miss = []
while todo:
    p = todo.pop(0)
    if p in seen: continue
    seen.add(p)
    f = os.path.join(out, p)
    if not os.path.exists(f):
        try: d = urllib.request.urlopen(base + p, timeout=40).read()
        except Exception as e: miss.append(p); continue
        os.makedirs(os.path.dirname(f) or '.', exist_ok=True); open(f, 'wb').write(d)
    t = open(f, 'rb').read().decode('latin1')
    if p.endswith(('.c', '.h', '.rc')):
        for m in re.findall(r'#\s*include\s+"([^"]+)"', t):
            for d in (posixpath.dirname(p), 'inc', 'drv', 'user'):
                q = posixpath.normpath(posixpath.join(d, m))
                if q not in seen and q not in todo: todo.append(q)
print('fetched', len(seen) - len(miss)); print('missing', [m for m in miss])
