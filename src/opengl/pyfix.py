# pyfix.py FILE... : the few Python 2 forms in Mesa 8's generator scripts, for Python 3 (tools/mkgl.sh)
# by the Retro Driver Consortium (initial development: ages2001)
import re, sys
for f in sys.argv[1:]:
    t = open(f, encoding='utf8').read().split('\n'); o = []; i = 0
    while i < len(t):
        l = t[i]
        m = re.match(r'(\s*)print\s+(.*)$', l)
        if m and m[2].startswith('"""'):
            o.append(m[1] + 'print(' + m[2])                         # a text over several lines
            while '"""' not in t[i + 1]: i += 1; o.append(t[i])
            i += 1; o.append(t[i].replace('"""', '""")', 1))
        elif m:
            body = m[2]
            c = re.search(r'\s*#[^"\']*$', body)                       # a comment at the end
            if c: body = body[:c.start()]
            body = body.rstrip()
            while body.endswith('\\'): i += 1; body = body[:-1] + t[i].strip()
            if body.endswith(','): o.append('%sprint(%s, end=" ")' % (m[1], body[:-1]))
            else: o.append('%sprint(%s)' % (m[1], body))
        else: o.append(l.replace('iteritems()', 'items()').replace('xrange(', 'range(').replace('import StringIO', 'import io as StringIO'))
        i += 1
    s = '\n'.join(o).replace('stdout=PIPE, shell=False)', 'stdout=PIPE, shell=False, universal_newlines=True)').replace('Popen(command, 1,', 'Popen(command,')
    open(f, 'w', encoding='utf8').write(s)
