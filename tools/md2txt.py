#!/usr/bin/env python3
"""md2txt.py - a Markdown text as a plain text file for Notepad of every Windows
by the Retro Driver Consortium (initial development: ages2001)

    tools/md2txt.py IN.md OUT.TXT        ASCII, 76 columns, CR/LF; pictures are left out

Headings are underlined, links keep their words (and their address when it is one
on the web), tables become lists under the name of their first column.
"""
import re, sys, textwrap
W = 76
def plain(s):
    s = re.sub(r'!\[[^\]]*\]\([^)]*\)', '', s)
    s = re.sub(r'\[([^\]]*)\]\((https?://[^)]*)\)', lambda m: m[1] if m[1] == m[2] else '%s (%s)' % (m[1], m[2]), s)
    s = re.sub(r'\[([^\]]*)\]\([^)]*\)', r'\1', s)
    keep = []                                                     # `code` stays as it is, without its marks
    s = re.sub(r'`([^`]*)`', lambda m: keep.append(m[1]) or '\0%d\0' % (len(keep) - 1), s)
    s = re.sub(r'\*\*(.+?)\*\*', r'\1', s); s = re.sub(r'(?<![\w*])[*_]([^*_\s](?:[^*_]*[^*_\s])?)[*_](?![\w*])', r'\1', s)
    s = re.sub(r'\\([\\`*_{}\[\]()#+.!|<>-])', r'\1', s)
    s = re.sub('\0(\\d+)\0', lambda m: keep[int(m[1])], s)
    for a, b in (('\u2013', '-'), ('\u2014', '-'), ('\u2019', "'"), ('\u201c', '"'), ('\u201d', '"'), ('\u2026', '...'), ('\u2192', '->'), ('\u00a0', ' ')): s = s.replace(a, b)
    return s
def fill(s, first='', rest=''):
    return textwrap.wrap(' '.join(s.split()), W, initial_indent=first, subsequent_indent=rest, break_long_words=False, break_on_hyphens=False) or []
def convert(t):
    L = t.replace('\r', '').split('\n'); o = []; i = 0
    def gap():
        if o and o[-1]: o.append('')
    while i < len(L):
        l = L[i]
        if l.startswith('```'):
            gap(); i += 1
            while i < len(L) and not L[i].startswith('```'): o.append(('    ' + L[i]).rstrip()); i += 1
            o.append(''); i += 1; continue
        m = re.match(r'(#+)\s+(.*)', l)
        if m:
            h = plain(m[2]).strip(); gap()
            if len(m[1]) < 3: o.append('') if o else None
            o.append(h); o.append(('=' if len(m[1]) == 1 else '-') * len(h)) if len(m[1]) < 4 else None; o.append(''); i += 1; continue
        if re.match(r'\s*([-*_])(\s*\1){2,}\s*$', l): gap(); i += 1; continue
        if l.startswith('|'):
            rows = []
            while i < len(L) and L[i].startswith('|'):
                c = [plain(x).strip() for x in re.split(r'(?<!\\)\|', L[i].strip().strip('|'))]
                if not all(re.fullmatch(r':?-+:?', x) for x in c): rows.append(c)
                i += 1
            gap(); head = rows[0]; wd = [max(len(r[k]) if k < len(r) else 0 for r in rows) for k in range(len(head))]
            if sum(wd) + 2 * len(wd) <= W:
                for n, r in enumerate(rows):
                    o.append('  '.join(x.ljust(w) for x, w in zip(r, wd)).rstrip())
                    if not n: o.append('  '.join('-' * w for w in wd))
            else:
                for r in rows[1:]:
                    o.extend(fill(r[0]))
                    for h, x in zip(head[1:], r[1:]):
                        if x: o.extend(fill((h + ': ' if h else '') + x, '    ', '        '))
            o.append(''); continue
        q = l.startswith('>'); s = re.sub(r'^>\s?', '', l) if q else l
        m = re.match(r'(\s*)([*+-]|\d+\.)\s+(.*)', s)
        if not s.strip(): gap(); i += 1; continue
        ind, mark, body = (m[1], m[2], m[3]) if m else ('', '', s.strip())
        i += 1
        while i < len(L):                                         # the rest of the paragraph
            n = re.sub(r'^>\s?', '', L[i]) if q else L[i]
            if not n.strip() or re.match(r'\s*([*+-]|\d+\.)\s+', n) or n.startswith(('#', '|', '```', '>')) or (not q and L[i].startswith('>')): break
            body += ' ' + n.strip(); i += 1
        body = plain(body)
        if not body.strip(): continue
        p = '    ' if q else ''; f = p + ind + ('* ' if mark in '*+-' and mark else mark + ' ' if mark else '')
        o.extend(fill(body, f, ' ' * len(f)))
    while o and not o[-1]: o.pop()
    r = []
    for l in o:
        if not (l == '' and len(r) > 1 and r[-1] == '' and r[-2] == ''): r.append(l)
    return '\r\n'.join(r) + '\r\n'
if __name__ == '__main__':
    if len(sys.argv) != 3: sys.exit(__doc__)
    t = convert(open(sys.argv[1], encoding='utf-8').read())
    try: b = t.encode('ascii')
    except UnicodeEncodeError as e: sys.exit('%s: a character Notepad of old Windows does not have: %r' % (sys.argv[1], t[max(0, e.start - 30):e.end + 10]))
    open(sys.argv[2], 'wb').write(b)
